// md2pdf: a Markdown file becomes a PDF (A4), with Qt only (QTextDocument reads the Markdown, QPdfWriter writes the pages).
//   md2pdf INPUT.md OUTPUT.pdf [--title "Title"] [--font-size POINTS] [--code-size POINTS] [--chapter-pages] [--no-header] [--no-outline]
// Tables, headings, lists, code blocks, images and the inline marks of GitHub Markdown are supported; the text may be Chinese (a CJK font of the
// system is used).
//   Page:     a header (the title, and on the right the chapter of the page) and a footer with "page / pages" on every page but the first
//             (--no-header: neither, as before). The title is --title, or else the first # heading.
//   Outline:  the PDF gets bookmarks for the # and ## headings, and links to headings ([text](#slug), slug as on GitHub) jump to their page
//             (--no-outline: neither). Qt's QPdfWriter has no API for either, so md2pdf appends them to the finished file as an incremental
//             update (new /Outlines objects, the link annotations Qt wrote for "md2pdf-goto:N" redefined as /Dest links, a new catalog).
//   Contents: a list whose items are each just a link to a heading (the table of contents) gets the page numbers, right-aligned with dots.
//   Code:     every fenced block sits in a shaded box with a border (two blocks in a row are two boxes); long lines wrap anywhere, the
//             continuation lines are indented and marked with a small hook; lines that start with "$ " are blue. Long words and paths in
//             text and table cells also wrap, so nothing runs past the right margin.
//   Breaks:   a line that starts with an arrow (U+2192, "-> result") inside a paragraph or a list item starts a new line, as written.
//             --chapter-pages: every # heading but the first starts a new page.
//   Images:   ![caption](file.png), paths relative to the Markdown file. Pixel images are shown at one image pixel per output pixel (144 dpi)
//             and scaled down to the width of the text, never up; SVG drawings are as wide as the text. The caption is printed centred under
//             the image and stays on its page.
//   Tables:   the header row repeats on every page. A table that would be cut by the end of a page starts on the next page instead (with the
//             caption line or heading right above it) when less than 40% of the page is left; with more room it is split there.
//   A heading is never left alone at the bottom of a page, and a code block shorter than a third of a page is not cut.
#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <set>
#include <utility>
#include <vector>
#include <cstdio>
#include <cstring>

#include <QAbstractTextDocumentLayout>
#include <QByteArray>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QFontDatabase>
#include <QFontInfo>
#include <QGuiApplication>
#include <QImage>
#include <QImageReader>
#include <QMarginsF>
#include <QPageLayout>
#include <QPageSize>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPdfWriter>
#include <QRegularExpression>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextFrame>
#include <QTextImageFormat>
#include <QTextLayout>
#include <QTextList>
#include <QTextOption>
#include <QTextTable>
#include <QTextTableFormat>
#include <QUrl>

namespace {

const int CaptionProperty = QTextFormat::UserProperty + 1;               // a block md2pdf added under an image
const QString GotoScheme = QStringLiteral("md2pdf-goto:");               // the href of an internal link while the PDF is written
const QChar BreakMark(0xE000);                                           // (private use) a line break the Markdown asks for, see preprocess()

struct Options {
    QString input, output, title;
    double pointSize = 10;
    double codeSize = 0;                                  // code blocks; 0 = 0.92 x pointSize
    bool chapterPages = false;
    bool headerFooter = true;
    bool outline = true;
};

struct Heading { int level; QString text; QString slug; QTextBlock block; int page = 0; qreal y = 0; };
struct CodeGroup { QTextBlock first, last; };
struct PageRect { int page; QRectF r; };
struct TocDots { int page; qreal x1, x2, y; };

// The document after layout, and what md2pdf paints around and under it.
struct Layout {
    Options opt;
    QTextDocument doc;
    QFont base;
    QString title;
    qreal pageW = 0, pageH = 0;          // the text area of one page, in the device pixels of the PDF (144 dpi)
    qreal headerH = 0, footerH = 0;      // the bands above and below it
    qreal pad = 0, hang = 0;             // code boxes: the inner padding; how far continuation lines are indented
    int pages = 0, breaks = 0, cut = 0, unresolved = 0;
    std::vector<Heading> headings;
    std::vector<CodeGroup> code;
    std::vector<QTextBlock> toc;
    std::vector<PageRect> boxes;         // the shaded code boxes (one per page a block runs over)
    std::vector<PageRect> hooks;         // the continuation marks of wrapped code lines
    std::vector<TocDots> dots;
};

// The first of these fonts that the system has: one with Chinese characters first.
QString pickFamily(const QStringList& wanted) {
    const QStringList have = QFontDatabase::families();
    for (const QString& w : wanted)
        for (const QString& h : have)
            if (h.compare(w, Qt::CaseInsensitive) == 0) return h;
    return QString();
}

bool isFence(const QString& t) { return t.startsWith(QLatin1String("```")) || t.startsWith(QLatin1String("~~~")); }
bool closesFence(const QString& t, const QString& mark) { return t.startsWith(mark) && QString(t).remove(mark.at(0)).trimmed().isEmpty(); }

// The Markdown as Qt should read it: a line that starts with an arrow continues a paragraph or list item on a new line (it gets a mark that
// lineBreaks() turns into a line break: a Markdown hard break would make Qt start a new list item, with its own number), and two images on
// consecutive lines become two paragraphs (each gets its own caption).
QString preprocess(const QString& md) {
    static const QRegularExpression imageOnly(QStringLiteral("^\\s*!\\[[^\\]]*\\]\\([^)]*\\)\\s*$"));
    QStringList out;
    bool fence = false;
    QString mark;
    for (QString l : md.split(QChar('\n'))) {
        if (l.endsWith(QChar('\r'))) l.chop(1);
        const QString t = l.trimmed();
        if (fence || isFence(t)) {
            if (!fence) { fence = true; mark = t.left(3); }
            else if (closesFence(t, mark)) fence = false;
            out << l;
            continue;
        }
        if (!out.isEmpty()) {
            QString& prev = out.last();
            const QString pt = prev.trimmed();
            const bool prevText = !pt.isEmpty() && !pt.startsWith(QChar('|')) && !pt.startsWith(QChar('#')) && !pt.startsWith(QLatin1String("<!--")) && !isFence(pt);
            if (imageOnly.match(l).hasMatch() && imageOnly.match(prev).hasMatch()) out << QString();
            else if (prevText && t.startsWith(QChar(0x2192))) l.insert(l.indexOf(QChar(0x2192)), BreakMark);
        }
        out << l;
    }
    return out.join(QChar('\n'));
}

// The marks of preprocess() become line breaks (with the space of the soft break before them).
void lineBreaks(QTextDocument& doc) {
    for (QTextCursor c = doc.find(QString(BreakMark)); !c.isNull(); c = doc.find(QString(BreakMark), c)) {
        const int at = c.selectionStart();
        if (at > 0 && doc.characterAt(at - 1).isSpace()) {
            c.setPosition(at - 1);
            c.setPosition(at + 1, QTextCursor::KeepAnchor);
        }
        c.insertText(QString(QChar(QChar::LineSeparator)));
    }
}

// The lines of each fenced code block, in order (Qt makes one text block per line, with nothing that tells two blocks in a row apart).
std::vector<QStringList> fenceContents(const QString& md) {
    std::vector<QStringList> fences;
    bool fence = false;
    QString mark;
    for (const QString& l : md.split(QChar('\n'))) {
        const QString t = l.trimmed();
        if (fence && closesFence(t, mark)) { fence = false; continue; }
        if (!fence && isFence(t)) { fence = true; mark = t.left(3); fences.emplace_back(); continue; }
        if (fence) fences.back() << t;
    }
    return fences;
}

// The anchor GitHub gives a heading: lower case, only letters, digits, marks, '_', '-' and spaces kept, spaces become '-'.
QString slugOf(const QString& text) {
    QString s;
    for (QChar c : text.toLower()) {
        const QChar::Category cat = c.category();
        if (c == QChar(' ') || c == QChar('-')) s += QChar('-');
        else if (c.isLetterOrNumber() || cat == QChar::Mark_NonSpacing || cat == QChar::Mark_SpacingCombining || cat == QChar::Mark_Enclosing
                 || cat == QChar::Punctuation_Connector) s += c;
    }
    return s;
}

void styleTables(QTextDocument& doc) {
    for (QTextFrame* f : doc.rootFrame()->childFrames()) {
        QTextTable* t = qobject_cast<QTextTable*>(f);
        if (!t) continue;
        QTextTableFormat tf = t->format();
        tf.setBorder(0.6);
        tf.setBorderBrush(QColor("#9aa4b2"));
        tf.setBorderStyle(QTextFrameFormat::BorderStyle_Solid);
        tf.setCellPadding(4);
        tf.setCellSpacing(0);
        tf.setTopMargin(5);                                                              // (Qt drops the bottom margin of a block above a table)
        tf.setWidth(QTextLength(QTextLength::PercentageLength, 100));
        tf.setHeaderRowCount(1);                                                         // repeated at the top of every page the table runs onto
        t->setFormat(tf);
        for (int r = 0; r < t->rows(); r++)                                               // an empty line Qt puts at the top of some cells (the first
            for (int c = 0; c < t->columns(); c++) {                                      // header cell after some blocks): the text sat a line low
                const QTextTableCell cell = t->cellAt(r, c);
                for (int guard = 0; guard < 4; guard++) {
                    const QTextBlock first = cell.firstCursorPosition().block();
                    if (!first.text().isEmpty() || first == cell.lastCursorPosition().block()) break;
                    QTextCursor del(first);
                    del.deleteChar();
                }
            }
        for (int c = 0; c < t->columns(); c++) {                                          // the header row: shaded and bold
            QTextTableCell cell = t->cellAt(0, c);
            QTextTableCellFormat cf = cell.format().toTableCellFormat();
            cf.setBackground(QColor("#e8edf3"));
            cell.setFormat(cf);
            QTextCursor cur = cell.firstCursorPosition();                                 // the text itself bold
            cur.setPosition(cell.lastCursorPosition().position(), QTextCursor::KeepAnchor);
            QTextCharFormat bold;
            bold.setFontWeight(QFont::Bold);
            cur.mergeCharFormat(bold);
        }
    }
}

// Every image of the Markdown text is loaded from its file (relative to the Markdown file) and given to the document. Returns the names of the
// SVG drawings (they are drawn for the full width of the page).
std::set<QString> loadImages(QTextDocument& doc, const QString& markdown, const QString& dir) {
    std::set<QString> svg;
    QRegularExpression re("!\\[[^\\]]*\\]\\(([^)\\s]+)\\)");
    for (auto it = re.globalMatch(markdown); it.hasNext();) {
        const QString name = it.next().captured(1);
        QImageReader reader(QFileInfo(name).isAbsolute() ? name : dir + "/" + name);
        const bool isSvg = reader.format() == "svg";
        if (isSvg && reader.size().isValid())                                            // a drawing: enough pixels for print (it is as wide as the page)
            reader.setScaledSize(reader.size() * (1800.0 / reader.size().width()));
        QImage img = reader.read();
        if (img.isNull()) { std::fprintf(stderr, "md2pdf: cannot load the image %s\n", qPrintable(name)); continue; }
        doc.addResource(QTextDocument::ImageResource, QUrl(name), img);
        if (isSvg) svg.insert(name);
    }
    return svg;
}

// How far a block is indented from the left edge of the text (list items, nested blocks).
qreal indentOf(const QTextDocument& doc, const QTextBlock& b) {
    qreal x = b.blockFormat().leftMargin() + b.blockFormat().indent() * doc.indentWidth();
    if (QTextList* l = b.textList()) x += l->format().indent() * doc.indentWidth();
    return x;
}

// A paragraph that holds only images: centred, with a caption block (the alt text) added under it.
void addCaptions(QTextDocument& doc, double pointSize) {
    std::vector<std::pair<QTextBlock, QString>> found;
    for (QTextBlock b = doc.begin(); b.isValid(); b = b.next()) {
        bool image = false, other = false;
        QString alt;
        for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment f = it.fragment();
            if (f.charFormat().isImageFormat()) { image = true; if (alt.isEmpty()) alt = f.charFormat().stringProperty(QTextFormat::ImageAltText); }
            else if (!QString(f.text()).remove(QChar(QChar::LineSeparator)).trimmed().isEmpty()) other = true;
        }
        if (image && !other) found.push_back({b, alt.trimmed()});
    }
    for (auto& [b, alt] : found) {
        QTextCursor c(b);
        QTextBlockFormat bf = b.blockFormat();
        bf.setAlignment(Qt::AlignHCenter);
        bf.setBottomMargin(alt.isEmpty() ? 8 : 2);
        c.setBlockFormat(bf);
        if (alt.isEmpty()) continue;
        const qreal indent = indentOf(doc, b);
        c.movePosition(QTextCursor::EndOfBlock);
        QTextBlockFormat cbf;
        cbf.setAlignment(Qt::AlignHCenter);
        cbf.setTopMargin(3);
        cbf.setBottomMargin(10);
        cbf.setLeftMargin(indent);
        cbf.setProperty(CaptionProperty, true);
        QTextCharFormat ccf;
        ccf.setFontPointSize(pointSize * 0.92);
        ccf.setForeground(QColor("#4b5563"));
        c.insertBlock(cbf, ccf);
        if (QTextList* l = c.block().textList()) { l->remove(c.block()); c.setBlockFormat(cbf); }
        c.insertText(alt, ccf);
    }
}

// Pixel images at one image pixel per output pixel, smaller when wider than the text (never larger); SVG drawings as wide as the text. No image
// is taller than most of a page (with its caption it has to fit on one).
void fitImages(QTextDocument& doc, qreal pageWidth, qreal pageHeight, const std::set<QString>& svg) {
    for (QTextBlock b = doc.begin(); b.isValid(); b = b.next())
        for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment f = it.fragment();
            if (!f.isValid() || !f.charFormat().isImageFormat()) continue;
            QTextImageFormat imf = f.charFormat().toImageFormat();
            const QImage img = doc.resource(QTextDocument::ImageResource, QUrl(imf.name())).value<QImage>();
            if (img.isNull()) continue;
            const qreal room = std::max<qreal>(pageWidth * 0.5, pageWidth - indentOf(doc, b));
            qreal w = svg.count(imf.name()) ? room : std::min<qreal>(room, img.width());
            if (w * img.height() / img.width() > pageHeight * 0.8) w = pageHeight * 0.8 * img.width() / img.height();
            imf.setWidth(w);
            imf.setHeight(w * img.height() / img.width());
            QTextCursor c(&doc);
            c.setPosition(f.position());
            c.setPosition(f.position() + f.length(), QTextCursor::KeepAnchor);
            c.setCharFormat(imf);
        }
}

// The fenced code blocks: which text blocks belong to which listing, found by their text (the lines of the fences in the Markdown). Qt also marks
// the paragraphs after a code block inside a list item as code (Qt 6.5): those, matched by no fence, become plain text again. If the fences
// cannot be found, a run of code lines (or a change of language) is one listing.
std::vector<CodeGroup> findCode(QTextDocument& doc, const std::vector<QStringList>& fences) {
    std::vector<QTextBlock> blocks;
    for (QTextBlock b = doc.begin(); b.isValid(); b = b.next())
        if (b.blockFormat().hasProperty(QTextFormat::BlockCodeFence)) blocks.push_back(b);
    std::vector<CodeGroup> groups;
    std::vector<bool> used(blocks.size(), false);
    size_t i = 0;
    bool ok = true;
    for (const QStringList& lines : fences) {
        const size_t n = std::max<size_t>(lines.size(), 1);
        size_t j = i;
        for (; j + n <= blocks.size(); j++) {
            bool match = true;
            for (size_t k = 0; k < n && match; k++) {
                if (k > 0 && blocks[j + k].previous() != blocks[j + k - 1]) match = false;
                else if (blocks[j + k].text().trimmed() != (lines.isEmpty() ? QString() : lines[(int)k])) match = false;
            }
            if (match) break;
        }
        if (j + n > blocks.size()) { ok = false; break; }
        groups.push_back({blocks[j], blocks[j + n - 1]});
        for (size_t k = 0; k < n; k++) used[j + k] = true;
        i = j + n;
    }
    if (ok) {
        for (size_t k = 0; k < blocks.size(); k++)
            if (!used[k]) {                                                              // a paragraph Qt took for code
                QTextBlockFormat bf = blocks[k].blockFormat();
                bf.clearProperty(QTextFormat::BlockCodeFence);
                bf.clearProperty(QTextFormat::BlockCodeLanguage);
                bf.clearProperty(QTextFormat::BlockNonBreakableLines);
                QTextCursor(blocks[k]).setBlockFormat(bf);
            }
        return groups;
    }
    std::fprintf(stderr, "md2pdf: the code blocks are not what the fences give; runs of code lines are taken as one block each\n");
    groups.clear();
    for (size_t k = 0; k < blocks.size(); k++) {
        const QTextBlock& b = blocks[k];
        if (k > 0 && b.previous() == blocks[k - 1]
            && b.blockFormat().stringProperty(QTextFormat::BlockCodeLanguage) == blocks[k - 1].blockFormat().stringProperty(QTextFormat::BlockCodeLanguage))
            groups.back().last = b;
        else groups.push_back({b, b});
    }
    return groups;
}

void styleCode(Layout& L) {
    for (const CodeGroup& g : L.code)
        for (QTextBlock b = g.first;; b = b.next()) {
            QTextBlockFormat bf = b.blockFormat();
            bf.setNonBreakableLines(false);                                              // wrap instead of running past the margin
            bf.setLeftMargin(bf.leftMargin() + L.pad + L.hang);
            bf.setTextIndent(-L.hang);                                                   // the first line at the box edge, the rest indented
            bf.setRightMargin(L.pad);
            bf.setTopMargin(b == g.first ? L.pad + 5 : 0);
            bf.setBottomMargin(b == g.last ? L.pad + 5 : 0);
            QTextCursor c(b);
            c.setBlockFormat(bf);
            c.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
            QTextCharFormat cf;
            cf.setFontPointSize(L.opt.codeSize > 0 ? L.opt.codeSize : L.opt.pointSize * 0.92);
            if (b.text().startsWith(QLatin1String("$ "))) cf.setForeground(QColor("#1e40af"));     // a command of a transcript
            c.mergeCharFormat(cf);
            if (b == g.last) break;
        }
}

// The headings with their GitHub anchors (a repeated one gets -1, -2, ... as on GitHub).
void findHeadings(Layout& L) {
    std::map<QString, int> used;
    for (QTextBlock b = L.doc.begin(); b.isValid(); b = b.next()) {
        const int level = b.blockFormat().headingLevel();
        if (level <= 0) continue;
        QString slug = slugOf(b.text().trimmed());
        const int n = used[slug]++;
        if (n > 0) slug += QStringLiteral("-%1").arg(n);
        L.headings.push_back({level, b.text().trimmed(), slug, b});
    }
}
int headingOf(const Layout& L, const QString& href) {
    if (href.startsWith(GotoScheme)) {
        const int h = href.mid(GotoScheme.size()).toInt();
        return h >= 0 && h < (int)L.headings.size() ? h : -1;
    }
    if (!href.startsWith(QChar('#'))) return -1;
    const QString want = QUrl::fromPercentEncoding(href.mid(1).toUtf8());
    for (size_t i = 0; i < L.headings.size(); i++)
        if (L.headings[i].slug == want) return (int)i;
    for (size_t i = 0; i < L.headings.size(); i++)
        if (L.headings[i].slug == slugOf(want)) return (int)i;
    return -1;
}
// The table of contents: list items that are only a link to a heading. Each gets a tab and its page number (filled in by numberToc).
void findToc(Layout& L) {
    for (QTextBlock b = L.doc.begin(); b.isValid(); b = b.next()) {
        if (!b.textList()) continue;
        QString href;
        bool links = true;
        for (QTextBlock::iterator it = b.begin(); !it.atEnd() && links; ++it) {
            const QTextFragment f = it.fragment();
            if (f.text().trimmed().isEmpty()) continue;
            const QTextCharFormat cf = f.charFormat();
            if (!cf.isAnchor() || (!href.isEmpty() && cf.anchorHref() != href)) links = false;
            href = cf.anchorHref();
        }
        if (!links || headingOf(L, href) < 0) continue;
        QTextCursor s(b);
        s.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        QTextCharFormat plain;                                                           // a contents line is black, not a blue underlined link;
        plain.setForeground(QColor("#111827"));                                          // a chapter is bold
        plain.setFontUnderline(false);
        if (L.headings[headingOf(L, href)].level == 1) plain.setFontWeight(QFont::Bold);
        s.mergeCharFormat(plain);
        QTextBlockFormat bf = b.blockFormat();                                           // one line each, close together
        bf.setTopMargin(L.headings[headingOf(L, href)].level == 1 ? 5 : 1);
        bf.setBottomMargin(1);
        s.setBlockFormat(bf);
        QTextCursor c(b);
        c.movePosition(QTextCursor::EndOfBlock);
        c.insertText(QStringLiteral("\t0"), c.charFormat());
        L.toc.push_back(b);
    }
}

int pageOfY(const Layout& L, qreal y) { return (int)std::floor((y + 0.5) / L.pageH); }
int pageOfLine(const Layout& L, const QRectF& r) { return pageOfY(L, r.center().y()); }   // (a line moved to the next page can start a hair above it)
QRectF lineRect(const QTextBlock& b, int i) {                                            // a line of a block of the root frame, in document coordinates
    return b.layout()->lineAt(i).rect().translated(b.layout()->position());
}

// Page breaks where the plain flow would cut something: before a table that does not fit in what is left of the page when that is less than 40%
// of it (the break goes before the short caption line or the heading right above it, so that they stay together), before a short code block that
// would be cut, before an image whose caption falls on the next page, and before a heading whose next block falls on the next page.
// Returns how many breaks were added; called until nothing changes.
int keepTogether(Layout& L) {
    QTextDocument& doc = L.doc;
    const qreal pageHeight = L.pageH;
    QAbstractTextDocumentLayout* lay = doc.documentLayout();
    auto pageOf = [&](qreal y) { return (int)(y / pageHeight); };
    auto breakBefore = [&](QTextBlock b, bool caption) {
        // what introduces it moves with it: one caption line right above a table or a listing (a short paragraph that ends with a colon), then headings
        QTextBlock prev = b.previous();
        const QString pt = prev.isValid() ? prev.text().trimmed() : QString();
        if (caption && prev.isValid() && prev.position() > 0 && prev.blockFormat().headingLevel() == 0 && !pt.isEmpty() && pt.size() < 90
            && (pt.endsWith(QChar(':')) || pt.endsWith(QChar(0xFF1A))) && lay->blockBoundingRect(prev).height() < pageHeight / 8)
            b = prev;
        for (prev = b.previous(); prev.isValid() && prev.position() > 0 && prev.blockFormat().headingLevel() > 0; prev = b.previous()) b = prev;
        if (b.blockFormat().pageBreakPolicy() & QTextFormat::PageBreak_AlwaysBefore) return false;
        QTextCursor c(b);
        QTextBlockFormat bf = b.blockFormat();
        bf.setPageBreakPolicy(QTextFormat::PageBreak_AlwaysBefore);
        c.setBlockFormat(bf);
        return true;
    };
    // Everything that is cut, with where it is; the one nearest to the start of the document is repaired first, because a break only moves what
    // comes after it (so a decision that was made stays right).
    std::vector<std::pair<qreal, std::function<bool()>>> cut;
    for (QTextFrame* f : doc.rootFrame()->childFrames()) {
        QTextTable* t = qobject_cast<QTextTable*>(f);
        if (!t) continue;
        const QRectF r = lay->frameBoundingRect(t);
        if (r.height() >= pageHeight * 0.92 || pageOf(r.top()) == pageOf(r.bottom() - 1)) continue;      // longer than a page: it has to be cut somewhere
        if (pageHeight - std::fmod(r.top(), pageHeight) >= pageHeight * 0.4) continue;                  // room enough: split it (the header repeats)
        cut.push_back({r.top(), [&, t]() {
            QTextBlock above = t->cellAt(0, 0).firstCursorPosition().block().previous();                  // the block right above the table
            if (above.isValid() && above.position() > 0) {
                const QString at = above.text().trimmed();
                const bool intro = above.blockFormat().headingLevel() > 0 || (!at.isEmpty() && at.size() < 90 && (at.endsWith(QChar(':')) || at.endsWith(QChar(0xFF1A))));
                if (intro && breakBefore(above, false)) return true;
                QTextBlock h = above.previous();                                                         // heading, a line or two, table: all three move
                if (!intro && h.isValid() && h.blockFormat().headingLevel() > 0 && lay->blockBoundingRect(above).height() < pageHeight / 12 && breakBefore(h, false)) return true;
            }
            QTextTableFormat tf = t->format();
            if (tf.pageBreakPolicy() & QTextFormat::PageBreak_AlwaysBefore) return false;
            tf.setPageBreakPolicy(QTextFormat::PageBreak_AlwaysBefore);
            t->setFormat(tf);
            return true;
        }});
    }
    for (const CodeGroup& g : L.code) {                                                  // a listing shorter than a third of a page is not cut
        const QRectF r0 = lay->blockBoundingRect(g.first), r1 = lay->blockBoundingRect(g.last);
        if (r0.isValid() && r1.isValid() && pageOf(r0.top()) != pageOf(r1.bottom() - 1) && r1.bottom() - r0.top() < pageHeight / 3) {
            const QTextBlock b = g.first;
            cut.push_back({r0.top(), [&, b]() { return breakBefore(b, true); }});
        }
    }
    for (QTextBlock b = doc.begin(); b.isValid(); b = b.next()) {
        const QTextBlock next = b.next();
        if (next.isValid() && next.blockFormat().boolProperty(CaptionProperty)) {         // an image and its caption: on one page
            const QRectF ri = lay->blockBoundingRect(b), rc = lay->blockBoundingRect(next);
            if (ri.isValid() && rc.isValid() && pageOf(ri.bottom() - 1) != pageOf(rc.bottom() - 1))
                cut.push_back({ri.top(), [&, b]() { return breakBefore(b, true); }});
        }
        if (b.blockFormat().headingLevel() <= 0 || !next.isValid()) continue;
        const QRectF rb = lay->blockBoundingRect(b), rn = lay->blockBoundingRect(next);
        if (!rb.isValid() || !rn.isValid() || pageOf(rb.top()) == pageOf(rn.bottom() - 1)) continue;
        bool picture = false;                                                            // a picture cannot be cut: it goes to the next page as a whole
        for (QTextBlock::iterator it = next.begin(); !it.atEnd(); ++it) if (it.fragment().charFormat().isImageFormat()) picture = true;
        const qreal left = pageHeight - std::fmod(rb.bottom(), pageHeight);              // what is left of the page under the heading
        if (picture || left < rb.height() * 1.6) cut.push_back({rb.top(), [&, b]() { return breakBefore(b, false); }});
    }
    std::sort(cut.begin(), cut.end(), [](const auto& x, const auto& y) { return x.first < y.first; });
    for (auto& c : cut) if (c.second()) return 1;
    return 0;
}

void paginate(Layout& L) {
    for (int guard = 0; guard < 400 && keepTogether(L); guard++) L.breaks++;          // (each break moves what follows: look again)
}

// Where each heading is: page and y of its first line.
void place(Layout& L) {
    for (Heading& h : L.headings) {
        if (h.block.layout()->lineCount() > 0) {
            const QRectF r = lineRect(h.block, 0);
            h.page = pageOfLine(L, r);
            h.y = std::max(r.top(), h.page * L.pageH);
        } else {
            h.y = L.doc.documentLayout()->blockBoundingRect(h.block).top();
            h.page = pageOfY(L, h.y);
        }
    }
}
// The page numbers of the contents, right-aligned at the right edge of the text. Returns whether anything changed. (Everything is measured
// first and changed after: a change makes Qt lay out the rest of the document again when it is measured next.)
bool numberToc(Layout& L) {
    struct Change { QTextBlock b; qreal tabAt; QString number; };
    std::vector<Change> changes;
    for (QTextBlock& b : L.toc) {
        QString href;
        for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) if (it.fragment().charFormat().isAnchor()) { href = it.fragment().charFormat().anchorHref(); break; }
        const int h = headingOf(L, href);
        if (h < 0) continue;
        const QTextLayout* tl = b.layout();
        const qreal width = tl->lineCount() > 0 ? tl->lineAt(0).width() : L.pageW - tl->position().x();
        changes.push_back({b, width - 2, QString::number(L.headings[h].page + 1)});
    }
    bool changed = false;
    QTextCursor edit(&L.doc);
    edit.beginEditBlock();
    for (const Change& c : changes) {
        QTextBlockFormat bf = c.b.blockFormat();
        const QList<QTextOption::Tab> tabs{QTextOption::Tab(c.tabAt, QTextOption::RightTab)};
        if (bf.tabPositions() != tabs) { bf.setTabPositions(tabs); QTextCursor(c.b).setBlockFormat(bf); changed = true; }
        const int tab = c.b.text().lastIndexOf(QChar('\t'));
        if (c.b.text().mid(tab + 1) == c.number) continue;
        QTextCursor cur(c.b);
        cur.setPosition(c.b.position() + tab + 1);
        cur.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        cur.insertText(c.number);
        changed = true;
    }
    edit.endEditBlock();
    return changed;
}
// What is painted around the text: the code boxes, the continuation hooks, the dots of the contents.
void decorate(Layout& L) {
    L.pages = L.doc.pageCount();
    for (const CodeGroup& g : L.code) {                                                  // the boxes: one per page the listing runs over
        std::map<int, QRectF> perPage;
        qreal left = L.pageW;
        for (QTextBlock b = g.first;; b = b.next()) {
            QTextLayout* tl = b.layout();
            for (int i = 0; i < tl->lineCount(); i++) {
                const QRectF r = lineRect(b, i);
                if (i == 0) left = std::min(left, r.left());
                QRectF& p = perPage[pageOfLine(L, r)];
                p = p.isNull() ? r : p.united(r);
                if (i > 0) L.hooks.push_back({pageOfLine(L, r), QRectF(r.left() - L.hang, r.top(), L.hang, r.height())});
            }
            if (b == g.last) break;
        }
        if (perPage.empty()) continue;
        const int firstPage = perPage.begin()->first, lastPage = perPage.rbegin()->first;
        for (auto& [page, r] : perPage) {
            const qreal top = page == firstPage ? r.top() - L.pad : page * L.pageH;
            const qreal bottom = page == lastPage ? r.bottom() + L.pad : (page + 1) * L.pageH;
            L.boxes.push_back({page, QRectF(QPointF(left - L.pad, top), QPointF(L.pageW, bottom))});
        }
    }
    for (QTextBlock& b : L.toc) {                                                        // dots between a contents line and its page number
        QTextLayout* tl = b.layout();
        const int tab = b.text().lastIndexOf(QChar('\t'));
        if (tab < 0 || tl->lineCount() == 0) continue;
        const QTextLine line = tl->lineForTextPosition(tab);
        if (!line.isValid()) continue;
        const QPointF o = tl->position();
        const qreal x1 = o.x() + line.cursorToX(tab) + 6, x2 = o.x() + line.cursorToX(tab + 1) - 6;
        if (x2 - x1 > 10) L.dots.push_back({pageOfLine(L, line.rect().translated(o)), x1, x2, o.y() + line.y() + line.ascent()});
    }
}

// Internal links point at "md2pdf-goto:N" (N = the heading) while the PDF is written: Qt turns them into link annotations with that URI, and
// addOutline() makes them jump to the heading.
void markLinks(Layout& L) {
    for (QTextBlock b = L.doc.begin(); b.isValid(); b = b.next())
        for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment f = it.fragment();
            const QTextCharFormat cf = f.charFormat();
            if (!cf.isAnchor() || !cf.anchorHref().startsWith(QChar('#'))) continue;
            const int h = headingOf(L, cf.anchorHref());
            if (h < 0) { L.unresolved++; continue; }
            QTextCursor c(&L.doc);
            c.setPosition(f.position());
            c.setPosition(f.position() + f.length(), QTextCursor::KeepAnchor);
            QTextCharFormat nf;
            nf.setAnchorHref(GotoScheme + QString::number(h));
            c.mergeCharFormat(nf);
        }
}

void setupWriter(QPdfWriter& pdf, const Options& opt) {
    pdf.setPageSize(QPageSize(QPageSize::A4));
    pdf.setPageMargins(opt.headerFooter ? QMarginsF(18, 9, 18, 9) : QMarginsF(18, 16, 18, 16), QPageLayout::Millimeter);
    pdf.setResolution(144);
    pdf.setCreator("AssemblyCore md2pdf");
}

// Everything up to the finished layout. pageWidth and pageHeight: the paint area of the PDF writer, in its pixels.
void build(Layout& L, const QString& markdownIn, qreal pageWidth, qreal pageHeight) {
    const Options& opt = L.opt;
    const QString family = pickFamily({"Microsoft JhengHei", "Noto Sans CJK TC", "Noto Sans TC", "WenQuanYi Zen Hei", "PingFang TC", "Microsoft YaHei", "DejaVu Sans", "Arial"});
    L.base = QFont(family.isEmpty() ? QFontDatabase::systemFont(QFontDatabase::GeneralFont).family() : family);
    L.base.setPointSizeF(opt.pointSize);
    const qreal mm = 144 / 25.4;
    L.headerH = opt.headerFooter ? 8 * mm : 0;
    L.footerH = opt.headerFooter ? 8 * mm : 0;
    L.pageW = pageWidth;
    L.pageH = pageHeight - L.headerH - L.footerH;
    L.pad = 7;
    L.hang = QFontInfo(L.base).pixelSize() * 1.6;

    const QString markdown = preprocess(markdownIn);
    QTextDocument& doc = L.doc;
    doc.setDefaultFont(L.base);
    doc.setDocumentMargin(0);
    doc.setMarkdown(markdown, QTextDocument::MarkdownDialectGitHub);
    lineBreaks(doc);
    QTextOption wrap = doc.defaultTextOption();
    wrap.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);                         // long words, paths and code lines never pass the margin
    doc.setDefaultTextOption(wrap);
    const std::set<QString> svg = loadImages(doc, markdown, QFileInfo(opt.input).absolutePath());   // (after setMarkdown: that forgets the resources given before)
    styleTables(doc);
    L.code = findCode(doc, fenceContents(markdown));
    styleCode(L);
    addCaptions(doc, opt.pointSize);
    findHeadings(L);
    findToc(L);
    if (L.title.isEmpty())
        for (const Heading& h : L.headings) if (h.level == 1) { L.title = h.text; break; }
    if (opt.chapterPages)
        for (const Heading& h : L.headings)
            if (h.level == 1 && h.block.position() > 0) {
                QTextBlockFormat bf = h.block.blockFormat();
                bf.setPageBreakPolicy(QTextFormat::PageBreak_AlwaysBefore);
                QTextCursor(h.block).setBlockFormat(bf);
            }
    doc.setPageSize(QSizeF(L.pageW, L.pageH));
    fitImages(doc, L.pageW, L.pageH, svg);
    markLinks(L);                                                                        // (before the layout: a format change lays out again)
    paginate(L);
    for (int round = 0; round < 4; round++) {                                            // the contents' page numbers (they can move pages themselves)
        place(L);
        if (!numberToc(L)) break;
        paginate(L);
    }
    place(L);
    L.cut = 0;                                                                           // tables that are still split over pages
    for (QTextFrame* f : doc.rootFrame()->childFrames())
        if (qobject_cast<QTextTable*>(f)) {
            const QRectF r = doc.documentLayout()->frameBoundingRect(f);
            if (pageOfY(L, r.top()) != pageOfY(L, r.bottom() - 1)) L.cut++;
        }
    decorate(L);
}

// One page: the header, the text of the page with the code boxes under it and the marks over it, the footer. The painter's origin is the top
// left corner of the writer's paint area.
void paintPage(QPainter& p, const Layout& L, int page) {
    const qreal top = page * L.pageH;
    QFont small = L.base;
    small.setPixelSize(std::max(8, (int)std::lround(QFontInfo(L.base).pixelSize() * 0.82)));
    if (L.opt.headerFooter && page > 0) {
        p.save();
        p.setFont(small);
        p.setPen(QColor("#6b7280"));
        QString chapter;
        for (const Heading& h : L.headings) if (h.level == 1 && h.page <= page && h.block.position() > 0) chapter = h.text;
        const QRectF band(0, 0, L.pageW, L.headerH * 0.62);
        if (chapter != L.title) p.drawText(band, Qt::AlignRight | Qt::AlignBottom, chapter);
        p.drawText(band, Qt::AlignLeft | Qt::AlignBottom, L.title);
        p.setPen(QPen(QColor("#c4cad3"), 1));
        p.drawLine(QPointF(0, L.headerH * 0.75), QPointF(L.pageW, L.headerH * 0.75));
        p.restore();
    }
    p.save();
    p.translate(0, L.headerH - top);
    const QRectF clip(0, top, L.pageW, L.pageH - 1);                                     // (not the first pixel row of the next page)
    p.setClipRect(clip);
    for (const PageRect& b : L.boxes)
        if (b.page == page) {
            p.setPen(QPen(QColor("#cfd6df"), 1));
            p.setBrush(QColor("#f4f6f9"));
            p.drawRoundedRect(b.r.adjusted(0.5, 0.5, -0.5, -0.5), 3, 3);
        }
    QAbstractTextDocumentLayout::PaintContext ctx;
    ctx.clip = clip;
    ctx.palette.setColor(QPalette::Text, Qt::black);
    L.doc.documentLayout()->draw(&p, ctx);
    p.setPen(QPen(QColor("#9aa3af"), 1.3));
    p.setBrush(Qt::NoBrush);
    for (const PageRect& h : L.hooks)
        if (h.page == page) {                                                            // a small hook: down, then right to the text
            const QRectF& r = h.r;
            const qreal x = r.left() + r.width() * 0.3, y0 = r.top() + r.height() * 0.15, y1 = r.top() + r.height() * 0.6, x1 = r.left() + r.width() * 0.8;
            QPainterPath path;
            path.moveTo(x, y0);
            path.lineTo(x, y1);
            path.lineTo(x1, y1);
            path.moveTo(x1 - 4, y1 - 3.5);
            path.lineTo(x1, y1);
            path.lineTo(x1 - 4, y1 + 3.5);
            p.drawPath(path);
        }
    p.setPen(QPen(QColor("#9ca3af"), 1.2, Qt::DotLine));
    for (const TocDots& d : L.dots)
        if (d.page == page) p.drawLine(QPointF(d.x1, d.y), QPointF(d.x2, d.y));
    p.restore();
    if (L.opt.headerFooter && page > 0) {
        p.save();
        p.setFont(small);
        p.setPen(QColor("#6b7280"));
        p.drawText(QRectF(0, L.headerH + L.pageH + L.footerH * 0.3, L.pageW, L.footerH * 0.7), Qt::AlignHCenter | Qt::AlignTop,
                   QStringLiteral("%1 / %2").arg(page + 1).arg(L.pages));
        p.restore();
    }
}

// ---- the outline and the internal links, appended to the PDF Qt wrote (an incremental update: the original bytes stay as they are) ----

QByteArray pdfText(const QString& s) {                                                   // a PDF text string: UTF-16BE with a byte order mark, as hex
    QByteArray out = "<FEFF";
    for (QChar c : s) out += QByteArray::number(c.unicode() + 0x10000, 16).right(4).toUpper();
    return out + ">";
}
QByteArray objectAt(const QByteArray& pdf, int num) {                                    // the text of "num 0 obj ... endobj" (without endobj)
    const QByteArray head = QByteArray::number(num) + " 0 obj";
    qsizetype at = -1;
    for (qsizetype from = 0; (at = pdf.indexOf(head, from)) >= 0; from = at + 1)
        if (at == 0 || pdf.at(at - 1) == '\n' || pdf.at(at - 1) == '\r') break;
    if (at < 0) return QByteArray();
    const qsizetype end = pdf.indexOf("endobj", at);
    return end < 0 ? QByteArray() : pdf.mid(at, end - at);
}
int refAfter(const QByteArray& text, const char* key) {                                 // "/Key N 0 R" -> N
    const QRegularExpression re(QString::fromLatin1(key) + QStringLiteral("\\s+(\\d+)\\s+0\\s+R"));
    const auto m = re.match(QString::fromLatin1(text));
    return m.hasMatch() ? m.captured(1).toInt() : -1;
}

bool addOutline(const QString& path, const Layout& L, const QPdfWriter& pdf) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return false;
    const QByteArray data = f.readAll();
    f.close();
    const qsizetype sx = data.lastIndexOf("startxref");
    const qsizetype tr = data.lastIndexOf("trailer");
    if (sx < 0 || tr < 0 || tr > sx) { std::fprintf(stderr, "md2pdf: no outline (the PDF has no classic trailer)\n"); return false; }
    const qlonglong prevXref = data.mid(sx + 9).trimmed().split('\n').first().trimmed().toLongLong();
    const QByteArray trailer = data.mid(tr, sx - tr);
    const int size = QRegularExpression(QStringLiteral("/Size\\s+(\\d+)")).match(QString::fromLatin1(trailer)).captured(1).toInt();
    const int root = refAfter(trailer, "/Root"), info = refAfter(trailer, "/Info");
    const QByteArray catalog = objectAt(data, root);
    const QByteArray pagesText = objectAt(data, refAfter(catalog, "/Pages"));
    std::vector<int> pageObjs;
    const qsizetype kids = pagesText.indexOf("/Kids");
    const qsizetype ka = pagesText.indexOf('[', kids), kb = pagesText.indexOf(']', ka);
    if (kids >= 0 && ka >= 0 && kb > ka) {
        const QRegularExpression ref(QStringLiteral("(\\d+)\\s+0\\s+R"));
        for (auto it = ref.globalMatch(QString::fromLatin1(pagesText.mid(ka, kb - ka))); it.hasNext();) pageObjs.push_back(it.next().captured(1).toInt());
    }
    if (size <= 0 || root < 0 || catalog.isEmpty() || (int)pageObjs.size() != L.pages) {
        std::fprintf(stderr, "md2pdf: no outline (cannot read the structure of the PDF Qt wrote)\n");
        return false;
    }
    const QRectF paint = pdf.pageLayout().paintRectPoints();
    const qreal fullH = pdf.pageLayout().fullRectPoints().height();
    const qreal scale = 72.0 / pdf.resolution();
    auto dest = [&](int h) {                                                             // [page /XYZ left top null]: a little above the heading
        const Heading& hd = L.headings[h];
        const qreal yPt = fullH - (paint.top() + (L.headerH + hd.y - hd.page * L.pageH) * scale) + 6;
        return QByteArray("[") + QByteArray::number(pageObjs[std::min<int>(hd.page, (int)pageObjs.size() - 1)]) + " 0 R /XYZ "
               + QByteArray::number(paint.left(), 'f', 1) + " " + QByteArray::number(yPt, 'f', 1) + " null]";
    };

    std::map<int, QByteArray> objs;                                                     // number -> body (between "N 0 obj" and "endobj")
    // the outline: # headings at the top, their ## headings under them (closed); ## headings before the first # heading at the top too
    struct Item { int heading; int num; std::vector<int> kids, kidNums; };
    std::vector<Item> tops;
    int next = size;
    const int outlines = next++;
    for (size_t i = 0; i < L.headings.size(); i++) {
        const Heading& h = L.headings[i];
        if (h.level == 1 || (h.level == 2 && tops.empty())) tops.push_back({(int)i, next++, {}, {}});
        else if (h.level == 2) tops.back().kids.push_back((int)i);
    }
    for (Item& t : tops) for (size_t k = 0; k < t.kids.size(); k++) t.kidNums.push_back(next++);
    int bookmarks = 0;
    for (size_t t = 0; t < tops.size(); t++) {
        const Item& it = tops[t];
        QByteArray o = "<<\n/Title " + pdfText(L.headings[it.heading].text) + "\n/Parent " + QByteArray::number(outlines) + " 0 R\n";
        if (t > 0) o += "/Prev " + QByteArray::number(tops[t - 1].num) + " 0 R\n";
        if (t + 1 < tops.size()) o += "/Next " + QByteArray::number(tops[t + 1].num) + " 0 R\n";
        if (!it.kids.empty())
            o += "/First " + QByteArray::number(it.kidNums.front()) + " 0 R\n/Last " + QByteArray::number(it.kidNums.back()) + " 0 R\n/Count -"
                 + QByteArray::number((int)it.kids.size()) + "\n";
        objs[it.num] = o + "/Dest " + dest(it.heading) + "\n>>\n";
        bookmarks++;
        for (size_t k = 0; k < it.kids.size(); k++) {
            QByteArray c = "<<\n/Title " + pdfText(L.headings[it.kids[k]].text) + "\n/Parent " + QByteArray::number(it.num) + " 0 R\n";
            if (k > 0) c += "/Prev " + QByteArray::number(it.kidNums[k - 1]) + " 0 R\n";
            if (k + 1 < it.kids.size()) c += "/Next " + QByteArray::number(it.kidNums[k + 1]) + " 0 R\n";
            objs[it.kidNums[k]] = c + "/Dest " + dest(it.kids[k]) + "\n>>\n";
            bookmarks++;
        }
    }
    if (!tops.empty())
        objs[outlines] = "<<\n/Type /Outlines\n/First " + QByteArray::number(tops.front().num) + " 0 R\n/Last " + QByteArray::number(tops.back().num)
                         + " 0 R\n/Count " + QByteArray::number((int)tops.size()) + "\n>>\n";
    // the internal links: Qt wrote each as a URI link to "md2pdf-goto:N"; the same object number becomes a link to the heading's place
    int links = 0;
    const QByteArray needle = "(" + GotoScheme.toLatin1();
    for (qsizetype at = 0; (at = data.indexOf(needle, at)) >= 0; at++) {
        const qsizetype objStart = data.lastIndexOf(" 0 obj", at);
        qsizetype numStart = objStart;
        while (numStart > 0 && data.at(numStart - 1) >= '0' && data.at(numStart - 1) <= '9') numStart--;
        const int num = data.mid(numStart, objStart - numStart).toInt();
        const QByteArray body = objectAt(data, num);
        const int h = data.mid(at + needle.size(), 12).split(')').first().toInt();
        const qsizetype r0 = body.indexOf("/Rect"), r1 = body.indexOf(']', r0);
        if (num <= 0 || body.isEmpty() || r0 < 0 || r1 < 0 || h < 0 || h >= (int)L.headings.size()) continue;
        QList<QByteArray> rect = body.mid(r0 + 5, r1 - r0 - 5).replace('[', ' ').simplified().split(' ');   // (a little taller than Qt's:
        if (rect.size() != 4) continue;                                                                    // it covers only the glyphs' middle)
        const double y1 = std::min(rect[1].toDouble(), rect[3].toDouble()) - 2, y2 = std::max(rect[1].toDouble(), rect[3].toDouble()) + 1.5;
        objs[num] = "<<\n/Type /Annot\n/Subtype /Link\n/Rect [" + rect[0] + " " + QByteArray::number(y1, 'f', 2) + " " + rect[2] + " "
                    + QByteArray::number(y2, 'f', 2) + "]\n/Border [0 0 0]\n/Dest " + dest(h) + "\n>>\n";
        links++;
    }
    if (!tops.empty()) {                                                                 // the catalog again, with the outline
        const qsizetype a = catalog.indexOf("<<"), b = catalog.lastIndexOf(">>");
        QString dict = QString::fromLatin1(catalog.mid(a + 2, b - a - 2));
        dict.remove(QRegularExpression(QStringLiteral("/PageMode\\s*/\\w+")));
        objs[root] = "<<" + dict.toLatin1() + "/Outlines " + QByteArray::number(outlines) + " 0 R\n/PageMode /UseOutlines\n>>\n";
    }
    if (objs.empty()) return true;
    QByteArray out = data;
    if (!out.endsWith('\n')) out += '\n';
    std::map<int, qlonglong> offsets;
    for (auto& [num, body] : objs) {
        offsets[num] = out.size();
        out += QByteArray::number(num) + " 0 obj\n" + body + "endobj\n";
    }
    const qlonglong xref = out.size();
    out += "xref\n0 1\n0000000000 65535 f \n";
    for (auto it = offsets.begin(); it != offsets.end();) {                              // contiguous runs of object numbers, one subsection each
        auto end = it;
        int n = 0;
        while (end != offsets.end() && end->first == it->first + n) { ++end; n++; }
        out += QByteArray::number(it->first) + " " + QByteArray::number(n) + "\n";
        for (; it != end; ++it) out += QByteArray::number(it->second).rightJustified(10, '0') + " 00000 n \n";
    }
    out += "trailer\n<<\n/Size " + QByteArray::number(std::max(next, size)) + "\n/Root " + QByteArray::number(root) + " 0 R\n";
    if (info >= 0) out += "/Info " + QByteArray::number(info) + " 0 R\n";
    const qsizetype id = trailer.indexOf("/ID");
    if (id >= 0) out += trailer.mid(id, trailer.indexOf(']', id) - id + 1) + "\n";
    out += "/Prev " + QByteArray::number(prevXref) + "\n>>\nstartxref\n" + QByteArray::number(xref) + "\n%%EOF\n";
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    f.write(out);
    f.close();
    std::printf("md2pdf: %d bookmark(s), %d link(s) to headings\n", bookmarks, links);
    return true;
}

// Options after INPUT OUTPUT. Returns false on an unknown option.
bool parseOptions(int argc, char** argv, Options& opt) {
    if (argc < 3) return false;
    opt.input = QString::fromLocal8Bit(argv[1]);
    opt.output = QString::fromLocal8Bit(argv[2]);
    for (int i = 3; i < argc; i++) {
        const char* a = argv[i];
        if (std::strcmp(a, "--title") == 0 && i + 1 < argc) opt.title = QString::fromUtf8(argv[++i]);
        else if (std::strcmp(a, "--font-size") == 0 && i + 1 < argc) opt.pointSize = QString::fromUtf8(argv[++i]).toDouble();
        else if (std::strcmp(a, "--code-size") == 0 && i + 1 < argc) opt.codeSize = QString::fromUtf8(argv[++i]).toDouble();
        else if (std::strcmp(a, "--chapter-pages") == 0) opt.chapterPages = true;
        else if (std::strcmp(a, "--no-header") == 0) opt.headerFooter = false;
        else if (std::strcmp(a, "--no-outline") == 0) opt.outline = false;
        else { std::fprintf(stderr, "md2pdf: unknown option %s\n", a); return false; }
    }
    if (opt.pointSize < 6 || opt.pointSize > 30) opt.pointSize = 10;
    if (opt.codeSize != 0 && (opt.codeSize < 6 || opt.codeSize > 30)) opt.codeSize = 0;
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    if (!qEnvironmentVariableIsSet("QT_QPA_PLATFORM")) qputenv("QT_QPA_PLATFORM", "offscreen");        // no window is needed
    QGuiApplication app(argc, argv);
    Layout L;
    if (!parseOptions(argc, argv, L.opt)) {
        std::fprintf(stderr, "usage: md2pdf INPUT.md OUTPUT.pdf [--title TITLE] [--font-size POINTS] [--code-size POINTS] [--chapter-pages] [--no-header] [--no-outline]\n");
        return 2;
    }
    QFile in(L.opt.input);
    if (!in.open(QIODevice::ReadOnly)) { std::fprintf(stderr, "md2pdf: cannot read %s\n", argv[1]); return 1; }
    const QString markdown = QString::fromUtf8(in.readAll());
    L.title = L.opt.title;

    QPdfWriter pdf(L.opt.output);
    setupWriter(pdf, L.opt);
    build(L, markdown, pdf.width(), pdf.height());
    if (!L.title.isEmpty()) pdf.setTitle(L.title);
    {
        QPainter p(&pdf);
        for (int page = 0; page < L.pages; page++) {
            if (page > 0) pdf.newPage();
            paintPage(p, L, page);
        }
    }
    std::printf("md2pdf: %d page(s), %d page break(s) added to keep tables, images and headings whole, %d table(s) split over pages\n", L.pages, L.breaks, L.cut);
    if (L.unresolved) std::printf("md2pdf: %d link(s) to a heading that does not exist\n", L.unresolved);
    if (L.opt.outline) addOutline(L.opt.output, L, pdf);
    std::printf("md2pdf: %s -> %s (font: %s)\n", argv[1], argv[2], qPrintable(L.base.family()));
    return 0;
}
