// Replays the chapter-4 GUI steps through the same services the block editor calls (BlockSession / BlockCatalog / Editor).
#include <cstdio>
#include <iostream>
#include "blocks/block_session.h"
#include "blocks/block_catalog.h"
using namespace acide::blocks;
using namespace asmcore::blocks;
static BlockSession S; static BlockCatalog C;
static void need(bool ok, const char* what, const std::string& err = "") { std::printf("%-58s %s %s\n", what, ok ? "ok" : "FAILED", err.c_str()); if (!ok) std::exit(1); }
static std::string sel() { return S.selection().empty() ? "" : *S.selection().begin(); }
static std::string typeOf(const std::string& id) { const Block* b = S.document().find(id); return b ? b->type : "?"; }
static size_t entry(const char* id) { const CatalogEntry* e = C.find(id); if (!e) { std::printf("no entry %s\n", id); std::exit(1);} auto v = S.fresh([&](Document& d){ return C.instantiate(*e, d); }); return S.place(v, 0, 0); }
static size_t typed(const char* t) { bool raw=false; auto v = S.fresh([&](Document& d){ return C.fromAssembler(d, t, &raw); }); return S.place(v, 0, 0); }
static void setp(const std::string& id, const char* part, const char* v) { Outcome o = S.apply([&](Editor& e){ return e.setPart(id, part, v); }); std::string w = std::string("setPart ") + typeOf(id) + "." + part + " = " + v; need(o.ok, w.c_str(), o.error); }
static void dragInto(const char* entryId, const std::string& container, const char* slot) {
  const CatalogEntry* e = C.find(entryId); auto v = S.fresh([&](Document& d){ return C.instantiate(*e, d); });
  S.beginGroup("drag");
  Outcome f = S.apply([&](Editor& ed){ return ed.newFloating(v, 900, 900); });
  Where w; w.section = 0; for (size_t i=0;i<S.document().sections.size();i++) if (S.document().sections[i].domain=="main") w.section=i; w.container = container; w.slot = slot;
  Outcome o = S.apply([&](Editor& ed){ return ed.joinSection(f.section, w); });
  S.endGroup();
  std::string m = std::string("drag ") + entryId + " into " + typeOf(container) + "." + slot; need(o.ok, m.c_str(), o.error);
  if (!o.ids.empty()) S.select(o.ids); else S.select(f.ids);
}
int main() {
  S.setDocument(importAsm(".main\n", "count"));                                   // New Empty Block Program
  std::printf("start: sections=%zu blocks=%zu\n", S.document().sections.size(), S.stats().blocks);
  need(typed(".csr AE_CTRL = 0x010") == 1, "Typeblock .csr (nothing selected) -> into empty Main"); std::string dir = sel(); std::printf("  selected %s (%s)\n", dir.c_str(), typeOf(dir).c_str());
  need(typed("start:") == 1, "Typeblock start: -> under the selection"); std::printf("  selected %s (%s)\n", sel().c_str(), typeOf(sel()).c_str());
  need(entry("type:set") == 1, "toolbox set (double-click)"); std::string set = sel();
  { const Block* b = S.document().find(set); std::printf("  set: name='%s' value=%s\n", b->get("name").c_str(), b->value("value") ? "plugged" : "HOLE"); }
  setp(set, "name", "total"); setp(set, "value", "0");
  { const Block* b = S.document().find(set); std::printf("  set.value now: %s '%s'\n", b->value("value") ? b->value("value")->type.c_str() : "HOLE", b->get("value").c_str()); }
  S.select({set});
  need(entry("type:loop") == 1, "toolbox loop (double-click), set selected"); std::string loop = sel();
  { const Block* b = S.document().find(loop); std::printf("  loop: mode=%s count=%s counter='%s'\n", b->get("mode").c_str(), b->get("count").c_str(), b->get("counter").c_str()); }
  setp(loop, "count", "4");
  dragInto("type:change", loop, "BODY"); std::string chg = sel(); std::printf("  dragged block %s (%s)\n", chg.c_str(), typeOf(chg).c_str());
  setp(chg, "name", "total"); setp(chg, "value", "3");
  S.select({loop});
  need(entry("type:if") == 1, "toolbox if (double-click), loop selected"); std::string ifb = sel();
  { const Block* b = S.document().find(ifb); std::printf("  if: cond='%s' test=%s\n", b->get("cond").c_str(), b->value("test") ? "plugged" : "HOLE"); }
  need(entry("type:v_cmp") == 1, "toolbox comparison (double-click), if selected"); std::string cmp = sel();
  { const Block* b = S.document().find(cmp); std::printf("  comparison %s: op='%s' in if.test=%s\n", cmp.c_str(), b->get("op").c_str(), S.document().find(ifb)->value("test") ? "yes" : "no"); }
  need(entry("type:v_var") == 1, "toolbox variable (double-click), comparison selected"); std::string var = sel();
  { const Block* c = S.document().find(cmp); std::printf("  variable %s name='%s' plugged a=%s\n", var.c_str(), S.document().find(var)->get("name").c_str(), c->value("a") && c->value("a")->id==var ? "yes":"no"); }
  setp(var, "name", "total");
  setp(cmp, "b", "12");
  setp(cmp, "op", "==");
  dragInto("type:csr_write8", ifb, "THEN"); std::string w1 = sel();
  { const Block* b = S.document().find(w1); std::printf("  write CSR: csr='%s' imm='%s'\n", b->get("csr").c_str(), b->get("imm").c_str()); }
  setp(w1, "csr", "AE_CTRL"); setp(w1, "imm", "0x01");
  S.apply([&](Editor& e){ return e.setComment(w1, "total is 12: OK"); });
  dragInto("type:csr_write8", ifb, "ELSE"); std::string w2 = sel();
  setp(w2, "csr", "AE_CTRL"); setp(w2, "imm", "0x02");
  S.apply([&](Editor& e){ return e.setComment(w2, "anything else: error"); });
  S.select({ifb});
  need(typed("done:") == 1, "Typeblock done: (if selected)");
  need(typed("JMP done") == 1, "Typeblock JMP done");
  const BlockSession::Stats st = S.stats();
  std::printf("stats: blocks=%zu floating=%zu raw=%zu problems=%zu\n", st.blocks, st.floatingStacks, st.rawBlocks, st.problems);
  for (auto& p : S.problems()) std::printf("  problem %s: %s\n", p.blockId.c_str(), p.message.c_str());
  FILE* f = std::fopen("gui.acblk", "w"); std::fputs(S.serialize().c_str(), f); std::fclose(f);
  f = std::fopen("gui.generated.asm", "w"); std::fputs(S.generated().text.c_str(), f); std::fclose(f);
  std::printf("wrote gui.acblk, gui.generated.asm\n");
}
