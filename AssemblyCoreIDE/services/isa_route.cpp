#include "isa_route.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <limits>
#include <queue>
#include <sstream>

namespace acide {

namespace {

using Pt = std::pair<double, double>;
const double kTol = 1.5;            // an end this close to an edge / a wire is on it
const double kGrid = 10;            // the routing grid (and the snap of a dragged box)
const double kMargin = 10;          // room kept around a box (with boxes at least 20 apart, the line half way between them is still free)
const double kPortGap = 12;         // ends of two wires on one side of a box at least this far apart; none this close to a corner
const double kBend = 60, kCross = 25, kAlong = 400, kAwayFromFacing = 30, kBackSide = 120;

bool near(double a, double b) { return std::abs(a - b) <= kTol; }

struct R { double x0, y0, x1, y1; };
R rectOf(const IsaBox& b) { return {b.x, b.y, b.x + b.w, b.y + b.h}; }
R grow(R r, double d) { return {r.x0 - d, r.y0 - d, r.x1 + d, r.y1 + d}; }
bool strictlyInside(const R& r, double x, double y) { return x > r.x0 + 1e-6 && x < r.x1 - 1e-6 && y > r.y0 + 1e-6 && y < r.y1 - 1e-6; }
bool overlaps(const R& a, const R& b) { return a.x0 < b.x1 && b.x0 < a.x1 && a.y0 < b.y1 && b.y0 < a.y1; }

// Is p on the segment a-b (axis-aligned or not)? `interior`: not at its ends.
bool onSegment(const Pt& p, const Pt& a, const Pt& b, bool interior = false) {
    const double minx = std::min(a.first, b.first), maxx = std::max(a.first, b.first);
    const double miny = std::min(a.second, b.second), maxy = std::max(a.second, b.second);
    if (p.first < minx - kTol || p.first > maxx + kTol || p.second < miny - kTol || p.second > maxy + kTol) return false;
    const double dx = b.first - a.first, dy = b.second - a.second;
    const double len = std::hypot(dx, dy);
    if (len < 1e-9) return near(p.first, a.first) && near(p.second, a.second) && !interior;
    const double dist = std::abs(dy * (p.first - a.first) - dx * (p.second - a.second)) / len;
    if (dist > kTol) return false;
    if (interior && ((near(p.first, a.first) && near(p.second, a.second)) || (near(p.first, b.first) && near(p.second, b.second)))) return false;
    return true;
}
bool onPolyline(const Pt& p, const std::vector<Pt>& pts) {
    for (size_t i = 0; i + 1 < pts.size(); i++) if (onSegment(p, pts[i], pts[i + 1])) return true;
    return false;
}
bool interiorOfPolyline(const Pt& p, const std::vector<Pt>& pts) {    // on it, but not its first or last point
    if (pts.empty()) return false;
    if ((near(p.first, pts.front().first) && near(p.second, pts.front().second)) || (near(p.first, pts.back().first) && near(p.second, pts.back().second))) return false;
    return onPolyline(p, pts);
}

// Which side of box b is p on; `next` is the neighbouring point of the wire (a vertical first segment means top or bottom).
char sideOf(const IsaBox& b, const Pt& p, const Pt& next) {
    const bool inX = p.first >= b.x - kTol && p.first <= b.x + b.w + kTol, inY = p.second >= b.y - kTol && p.second <= b.y + b.h + kTol;
    const bool L = near(p.first, b.x) && inY, Rr = near(p.first, b.x + b.w) && inY, T = near(p.second, b.y) && inX, B = near(p.second, b.y + b.h) && inX;
    const bool vertical = std::abs(next.first - p.first) < kTol;
    if (vertical) { if (T) return 'T'; if (B) return 'B'; }
    else { if (L) return 'L'; if (Rr) return 'R'; }
    if (T) return 'T';
    if (B) return 'B';
    if (L) return 'L';
    if (Rr) return 'R';
    return 0;
}

double snap(double v) { return std::round(v / kGrid) * kGrid; }

// ---- the routing grid ---------------------------------------------------------------------------------------------------------------------
struct Grid {
    std::vector<double> xs, ys;
    std::vector<R> obstacles;                                  // grown by kMargin
    std::vector<uint8_t> blocked;                              // per node
    std::vector<int8_t> rayDir;                                // per node: -1, or the direction a port's ray leaves along (0 +x, 1 -x, 2 +y, 3 -y)
    std::vector<uint8_t> occH, occV;                           // another wire runs horizontally / vertically through the node
    std::vector<uint8_t> edgeR, edgeD;                         // the segment to the right / downward neighbour runs through an obstacle
    size_t nx() const { return xs.size(); }
    size_t ny() const { return ys.size(); }
    size_t id(size_t i, size_t j) const { return j * xs.size() + i; }
    static long find(const std::vector<double>& v, double x) {
        auto it = std::lower_bound(v.begin(), v.end(), x - 1e-6);
        if (it == v.end() || std::abs(*it - x) > 1e-6) return -1;
        return (long)(it - v.begin());
    }
    long node(double x, double y) const {
        const long i = find(xs, x), j = find(ys, y);
        return i < 0 || j < 0 ? -1 : (long)id((size_t)i, (size_t)j);
    }
    Pt at(size_t n) const { return {xs[n % xs.size()], ys[n / xs.size()]}; }
    bool insideObstacle(double x, double y) const {
        for (const R& r : obstacles) if (strictlyInside(r, x, y)) return true;
        return false;
    }
};

const int kDx[4] = {1, -1, 0, 0}, kDy[4] = {0, 0, 1, -1};
int opposite(int d) { return d ^ 1; }

void addLine(std::vector<double>& v, double x) { v.push_back(x); }
void unique(std::vector<double>& v) {
    std::sort(v.begin(), v.end());
    std::vector<double> o;
    for (double x : v) if (o.empty() || std::abs(x - o.back()) > 1e-6) o.push_back(x);
    v.swap(o);
}

struct Port { long node; int dirOut; double cost; Pt p; };

class Router {
public:
    Router(IsaLayout& L, const IsaEnds& ends) : L_(L), ends_(ends) {}

    // (re)build the grid: the lines of every box edge (and its grown edge), every wire point, the grid over the whole canvas and some room around it
    void buildGrid(const std::vector<Pt>& extra) {
        Grid& g = g_;
        g = Grid();
        double maxX = L_.width, maxY = L_.height;
        auto cover = [&](double x, double y) { maxX = std::max(maxX, x); maxY = std::max(maxY, y); };
        for (const IsaBox& b : L_.boxes) {
            const R r = rectOf(b), m = grow(r, kMargin);
            addLine(g.xs, r.x0); addLine(g.xs, r.x1); addLine(g.xs, m.x0); addLine(g.xs, m.x1);
            addLine(g.ys, r.y0); addLine(g.ys, r.y1); addLine(g.ys, m.y0); addLine(g.ys, m.y1);
            g.obstacles.push_back(m);
            cover(r.x1, r.y1);
        }
        if (L_.devslot.present) {
            const IsaRect a = isaDevslotArea(L_);
            const R r{a.x, a.y, a.x + a.w, a.y + a.h}, m = grow(r, kMargin);
            addLine(g.xs, m.x0); addLine(g.xs, m.x1); addLine(g.ys, m.y0); addLine(g.ys, m.y1);
            addLine(g.ys, isaDevslotBusY(L_));
            g.obstacles.push_back(m);
            cover(r.x1, r.y1);
        }
        for (const IsaWire& w : L_.wires)
            for (const Pt& p : w.points) { addLine(g.xs, p.first); addLine(g.ys, p.second); cover(p.first, p.second); }
        for (const Pt& p : L_.devslot.trunk) { addLine(g.xs, p.first); addLine(g.ys, p.second); }
        for (const Pt& p : extra) { addLine(g.xs, p.first); addLine(g.ys, p.second); }
        for (double x = 0; x <= maxX + 60 + 1e-6; x += kGrid) addLine(g.xs, x);
        for (double y = 0; y <= maxY + 60 + 1e-6; y += kGrid) addLine(g.ys, y);
        unique(g.xs);
        unique(g.ys);
        // (nothing left of 0 or above 0: the canvas starts there)
        g.xs.erase(std::remove_if(g.xs.begin(), g.xs.end(), [](double x) { return x < -1e-6; }), g.xs.end());
        g.ys.erase(std::remove_if(g.ys.begin(), g.ys.end(), [](double y) { return y < -1e-6; }), g.ys.end());
        const size_t n = g.nx() * g.ny();
        g.blocked.assign(n, 0);
        g.rayDir.assign(n, -1);
        g.edgeR.assign(n, 1);
        g.edgeD.assign(n, 1);
        for (size_t j = 0; j < g.ny(); j++)
            for (size_t i = 0; i < g.nx(); i++) {
                const size_t k = g.id(i, j);
                g.blocked[k] = g.insideObstacle(g.xs[i], g.ys[j]) ? 1 : 0;
                if (i + 1 < g.nx()) g.edgeR[k] = g.insideObstacle((g.xs[i] + g.xs[i + 1]) / 2, g.ys[j]) ? 1 : 0;
                if (j + 1 < g.ny()) g.edgeD[k] = g.insideObstacle(g.xs[i], (g.ys[j] + g.ys[j + 1]) / 2) ? 1 : 0;
            }
    }

    // the other wires (everything but `self`) as occupancy of the grid
    void markOthers(const std::string& self) {
        Grid& g = g_;
        g.occH.assign(g.blocked.size(), 0);
        g.occV.assign(g.blocked.size(), 0);
        auto mark = [&](const std::vector<Pt>& pts) {
            for (size_t k = 0; k + 1 < pts.size(); k++) {
                const Pt a = pts[k], b = pts[k + 1];
                const bool h = std::abs(a.second - b.second) < 1e-6, v = std::abs(a.first - b.first) < 1e-6;
                if (h) {
                    const long j = Grid::find(g.ys, a.second);
                    if (j < 0) continue;
                    for (size_t i = 0; i < g.nx(); i++)
                        if (g.xs[i] >= std::min(a.first, b.first) - 1e-6 && g.xs[i] <= std::max(a.first, b.first) + 1e-6) g.occH[g.id(i, (size_t)j)] = 1;
                } else if (v) {
                    const long i = Grid::find(g.xs, a.first);
                    if (i < 0) continue;
                    for (size_t j = 0; j < g.ny(); j++)
                        if (g.ys[j] >= std::min(a.second, b.second) - 1e-6 && g.ys[j] <= std::max(a.second, b.second) + 1e-6) g.occV[g.id((size_t)i, j)] = 1;
                }
            }
        };
        for (const IsaWire& w : L_.wires) if (w.id != self) mark(w.points);
        mark(L_.devslot.trunk);
    }

    // A port: node `n` on an edge (inside the grown box) and the ray that leaves it until the first node outside every obstacle.
    bool openRay(long n, int dir) {
        Grid& g = g_;
        long i = (long)((size_t)n % g.nx()), j = (long)((size_t)n / g.nx());
        std::vector<long> ray;
        for (;;) {
            ray.push_back((long)g.id((size_t)i, (size_t)j));
            const long cur = ray.back();
            const Pt p = g.at((size_t)cur);
            if (!g.insideObstacle(p.first, p.second) && ray.size() > 1) break;
            i += kDx[dir];
            j += kDy[dir];
            if (i < 0 || j < 0 || i >= (long)g.nx() || j >= (long)g.ny()) return false;
        }
        for (size_t k = 0; k + 1 < ray.size(); k++) g.rayDir[(size_t)ray[k]] = (int8_t)dir;
        return true;
    }

    // the places on the sides of box b a wire may leave from / arrive at, best first; `toward` is roughly where the other end is
    std::vector<Port> portsOf(const IsaBox& b, const Pt& toward, const std::vector<Pt>& used) {
        std::vector<Port> out;
        const double cx = b.x + b.w / 2, cy = b.y + b.h / 2;
        struct S { char side; int dir; double penalty; };
        const double dx = toward.first - cx, dy = toward.second - cy;
        auto pen = [&](bool facing, bool sameWay) { return facing ? 0.0 : sameWay ? kAwayFromFacing : kBackSide; };
        const S sides[4] = {
            {'R', 0, pen(toward.first > b.x + b.w, dx > 0)},
            {'L', 1, pen(toward.first < b.x, dx < 0)},
            {'B', 2, pen(toward.second > b.y + b.h, dy > 0)},
            {'T', 3, pen(toward.second < b.y, dy < 0)},
        };
        for (const S& s : sides) {
            const bool horiz = s.side == 'T' || s.side == 'B';
            const double lo = (horiz ? b.x : b.y) + kPortGap, hi = (horiz ? b.x + b.w : b.y + b.h) - kPortGap;
            const double edge = s.side == 'R' ? b.x + b.w : s.side == 'L' ? b.x : s.side == 'B' ? b.y + b.h : b.y;
            const double want = std::max(lo, std::min(hi, horiz ? toward.first : toward.second));
            for (double v = std::ceil(lo / kGrid) * kGrid; v <= hi + 1e-6; v += kGrid) {
                const Pt p = horiz ? Pt(v, edge) : Pt(edge, v);
                bool free = true;
                for (const Pt& u : used) if (std::abs(u.first - p.first) < kPortGap && std::abs(u.second - p.second) < kPortGap) free = false;
                if (!free) continue;
                const long n = g_.node(p.first, p.second);
                if (n < 0) continue;
                if (!openRay(n, s.dir)) continue;
                out.push_back({n, s.dir, s.penalty + 0.5 * std::abs(v - want), p});
            }
        }
        return out;
    }

    // the nodes of a polyline (a branch starts or ends on one of them)
    std::vector<long> nodesOn(const std::vector<Pt>& pts) {
        std::vector<long> out;
        for (size_t k = 0; k + 1 < pts.size(); k++) {
            const Pt a = pts[k], b = pts[k + 1];
            if (std::abs(a.second - b.second) < 1e-6) {
                const long j = Grid::find(g_.ys, a.second);
                if (j < 0) continue;
                for (size_t i = 0; i < g_.nx(); i++)
                    if (g_.xs[i] >= std::min(a.first, b.first) - 1e-6 && g_.xs[i] <= std::max(a.first, b.first) + 1e-6) out.push_back((long)g_.id(i, (size_t)j));
            } else if (std::abs(a.first - b.first) < 1e-6) {
                const long i = Grid::find(g_.xs, a.first);
                if (i < 0) continue;
                for (size_t j = 0; j < g_.ny(); j++)
                    if (g_.ys[j] >= std::min(a.second, b.second) - 1e-6 && g_.ys[j] <= std::max(a.second, b.second) + 1e-6) out.push_back((long)g_.id((size_t)i, j));
            }
        }
        std::sort(out.begin(), out.end());
        out.erase(std::unique(out.begin(), out.end()), out.end());
        out.erase(std::remove_if(out.begin(), out.end(), [&](long n) { return g_.blocked[(size_t)n] && g_.rayDir[(size_t)n] < 0; }), out.end());
        return out;
    }

    struct Start { long node; int dir; double cost; };            // dir 4: any first direction
    struct Goal { long node; int arriveDir; double cost; };       // arriveDir -1: from anywhere

    // A* over (node, direction). Returns the points of the cheapest course, or nothing.
    std::vector<Pt> search(const std::vector<Start>& starts, const std::vector<Goal>& goals) {
        const Grid& g = g_;
        if (starts.empty() || goals.empty()) return {};
        const size_t N = g.blocked.size();
        std::vector<double> best(N * 5, std::numeric_limits<double>::infinity());
        std::vector<long> from(N * 5, -1);
        std::map<long, std::vector<const Goal*>> goalAt;
        double gx0 = 1e18, gy0 = 1e18, gx1 = -1e18, gy1 = -1e18;
        for (const Goal& G : goals) {
            goalAt[G.node].push_back(&G);
            const Pt p = g.at((size_t)G.node);
            gx0 = std::min(gx0, p.first); gx1 = std::max(gx1, p.first); gy0 = std::min(gy0, p.second); gy1 = std::max(gy1, p.second);
        }
        auto h = [&](size_t n) {
            const Pt p = g.at(n);
            const double dx = p.first < gx0 ? gx0 - p.first : p.first > gx1 ? p.first - gx1 : 0;
            const double dy = p.second < gy0 ? gy0 - p.second : p.second > gy1 ? p.second - gy1 : 0;
            return dx + dy;
        };
        using Q = std::pair<double, long>;                         // (f, state)
        std::priority_queue<Q, std::vector<Q>, std::greater<Q>> open;
        for (const Start& s : starts) {
            const long st = s.node * 5 + s.dir;
            if (s.cost < best[(size_t)st]) { best[(size_t)st] = s.cost; open.push({s.cost + h((size_t)s.node), st}); }
        }
        long done = -1;
        double doneCost = std::numeric_limits<double>::infinity();
        while (!open.empty()) {
            const Q q = open.top();
            open.pop();
            if (q.first >= doneCost) break;
            const long st = q.second;
            const size_t n = (size_t)(st / 5);
            const int d = (int)(st % 5);
            const double c = best[(size_t)st];
            if (q.first > c + h(n) + 1e-9) continue;               // stale
            const auto ga = goalAt.find((long)n);
            if (ga != goalAt.end())
                for (const Goal* G : ga->second)
                    if ((G->arriveDir < 0 || G->arriveDir == d) && c + G->cost < doneCost) { doneCost = c + G->cost; done = st; }
            const size_t i = n % g.nx(), j = n / g.nx();
            for (int nd = 0; nd < 4; nd++) {
                if (d < 4 && nd == opposite(d)) continue;
                const long ni = (long)i + kDx[nd], nj = (long)j + kDy[nd];
                if (ni < 0 || nj < 0 || ni >= (long)g.nx() || nj >= (long)g.ny()) continue;
                const size_t m = g.id((size_t)ni, (size_t)nj);
                // a port's ray (through the room around its own box) is only travelled along; everything else only over free nodes and segments
                const bool rayN = g.rayDir[n] >= 0, rayM = g.rayDir[m] >= 0;
                const bool along = (rayN && (nd == g.rayDir[n] || nd == opposite(g.rayDir[n]))) || (rayM && (nd == g.rayDir[m] || nd == opposite(g.rayDir[m])));
                if ((rayN || rayM) && !along) continue;
                if ((!rayN && g.blocked[n]) || (!rayM && g.blocked[m])) continue;
                if (!along && (nd == 0 ? g.edgeR[n] : nd == 1 ? g.edgeR[m] : nd == 2 ? g.edgeD[n] : g.edgeD[m])) continue;
                const Pt a = g.at(n), b = g.at(m);
                double cost = std::abs(b.first - a.first) + std::abs(b.second - a.second);
                if (d < 4 && nd != d) cost += kBend;
                const bool horiz = nd < 2;
                if (horiz ? (g.occH[n] && g.occH[m]) : (g.occV[n] && g.occV[m])) cost += kAlong;
                else if (horiz ? g.occV[m] : g.occH[m]) cost += kCross;
                const long ns = (long)m * 5 + nd;
                if (c + cost < best[(size_t)ns]) {
                    best[(size_t)ns] = c + cost;
                    from[(size_t)ns] = st;
                    open.push({c + cost + h(m), ns});
                }
            }
        }
        if (done < 0) return {};
        std::vector<Pt> pts;
        for (long st = done; st >= 0; st = from[(size_t)st]) pts.push_back(g.at((size_t)(st / 5)));
        std::reverse(pts.begin(), pts.end());
        return simplify(pts);
    }

    static std::vector<Pt> simplify(const std::vector<Pt>& in) {
        std::vector<Pt> out;
        for (const Pt& p : in) {
            if (!out.empty() && std::abs(out.back().first - p.first) < 1e-6 && std::abs(out.back().second - p.second) < 1e-6) continue;
            if (out.size() >= 2) {
                const Pt& a = out[out.size() - 2];
                const Pt& b = out.back();
                if ((std::abs(a.first - b.first) < 1e-6 && std::abs(b.first - p.first) < 1e-6) || (std::abs(a.second - b.second) < 1e-6 && std::abs(b.second - p.second) < 1e-6)) {
                    out.back() = p;
                    continue;
                }
            }
            out.push_back(p);
        }
        return out;
    }

    // the ends of every wire not routed in this batch that lie on box b (their ports are taken)
    std::vector<Pt> usedPorts(const std::set<std::string>& rerouting) const {
        std::vector<Pt> u;
        for (const IsaWire& w : L_.wires) {
            if (rerouting.count(w.id) || w.points.size() < 2) continue;
            u.push_back(w.points.front());
            u.push_back(w.points.back());
        }
        if (L_.devslot.trunk.size() >= 2 && !rerouting.count("#trunk")) u.push_back(L_.devslot.trunk.front());
        return u;
    }

    Pt centreOf(const IsaEnd& e) const {
        if (e.kind == IsaEnd::Box) if (const IsaBox* b = L_.box(e.id)) return {b->x + b->w / 2, b->y + b->h / 2};
        if (e.kind == IsaEnd::Wire) if (const IsaWire* w = L_.wire(e.id)) {
            double x = 0, y = 0;
            for (const Pt& p : w->points) { x += p.first; y += p.second; }
            return {x / (double)w->points.size(), y / (double)w->points.size()};
        }
        return {e.x, e.y};
    }

    // Where a junction's trunk heads: the box its first branch ends at.
    const IsaEnd* junctionTarget(const std::string& trunk) const {
        for (const IsaWire& w : L_.wires) {
            const auto e = ends_.find(w.id);
            if (e != ends_.end() && e->second.from.kind == IsaEnd::Wire && e->second.from.id == trunk && e->second.to.kind == IsaEnd::Box) return &e->second.to;
        }
        return nullptr;
    }

    bool route(const std::string& id, std::vector<Pt>& used) {
        IsaWire* w = nullptr;
        for (IsaWire& x : L_.wires) if (x.id == id) w = &x;
        const auto e = ends_.find(id);
        if (!w || e == ends_.end()) return false;
        const IsaEnd& A = e->second.from;
        const IsaEnd* Bp = &e->second.to;
        const bool junction = Bp->kind == IsaEnd::Junction;
        if (junction) {
            Bp = junctionTarget(id);
            if (!Bp) return false;
        }
        const IsaEnd& B = *Bp;
        markOthers(id);
        std::fill(g_.rayDir.begin(), g_.rayDir.end(), (int8_t)-1);
        std::vector<Start> starts;
        std::vector<Goal> goals;
        const Pt towardB = centreOf(B), towardA = centreOf(A);
        if (A.kind == IsaEnd::Box) {
            const IsaBox* b = L_.box(A.id);
            if (!b) return false;
            for (const Port& p : portsOf(*b, towardB, used)) starts.push_back({p.node, p.dirOut, p.cost});
        } else if (A.kind == IsaEnd::Wire) {
            const IsaWire* pw = L_.wire(A.id);
            if (!pw) return false;
            for (long n : nodesOn(pw->points)) starts.push_back({n, 4, 0});
        } else {
            const long n = g_.node(A.x, A.y);
            if (n >= 0) starts.push_back({n, 4, 0});
        }
        if (B.kind == IsaEnd::Box) {
            const IsaBox* b = L_.box(B.id);
            if (!b) return false;
            for (const Port& p : portsOf(*b, towardA, used)) goals.push_back({p.node, opposite(p.dirOut), p.cost});
        } else if (B.kind == IsaEnd::Wire) {
            const IsaWire* pw = L_.wire(B.id);
            if (!pw) return false;
            for (long n : nodesOn(pw->points)) goals.push_back({n, -1, 0});
        } else {
            const long n = g_.node(B.x, B.y);
            if (n >= 0) goals.push_back({n, -1, 0});
        }
        std::vector<Pt> pts = search(starts, goals);
        if (pts.size() < 2) {
            fallback(*w, A, B);
            return false;
        }
        if (junction) {                                            // the trunk stops where its first branch would turn in: at the last bend
            if (pts.size() >= 3) pts.pop_back();
            else {
                Pt m((pts[0].first + pts[1].first) / 2, (pts[0].second + pts[1].second) / 2);
                if (std::abs(pts[0].first - pts[1].first) < 1e-6) m.second = snap(m.second); else m.first = snap(m.first);
                pts[1] = m;
            }
        }
        w->points = pts;
        if (A.kind == IsaEnd::Box) used.push_back(pts.front());
        if (B.kind == IsaEnd::Box && !junction) used.push_back(pts.back());
        return true;
    }

    // no course found: an elbow between the facing sides (it crosses something; reported)
    void fallback(IsaWire& w, const IsaEnd& A, const IsaEnd& B) {
        const Pt a = centreOf(A), b = centreOf(B);
        w.points = {a, {b.first, a.second}, b};
    }

    // the line from the devslot's box to the bus over the cards
    bool routeTrunk(std::vector<Pt>& used) {
        IsaDevSlot& S = L_.devslot;
        const IsaBox* b = S.present && !S.from.empty() ? L_.box(S.from) : nullptr;
        if (!b) { S.trunk.clear(); return true; }
        S.trunk.clear();                                           // (its own old course is not another wire)
        markOthers(std::string());
        std::fill(g_.rayDir.begin(), g_.rayDir.end(), (int8_t)-1);
        const IsaRect area = isaDevslotArea(L_);
        const double busY = isaDevslotBusY(L_);
        std::vector<Start> starts;
        std::vector<Goal> goals;
        const Pt toward(std::max(area.x, std::min(area.x + area.w, b->x + b->w / 2)), busY);
        for (const Port& p : portsOf(*b, toward, used)) starts.push_back({p.node, p.dirOut, p.cost});
        const long j = Grid::find(g_.ys, busY);
        if (j >= 0)
            for (size_t i = 0; i < g_.nx(); i++) {
                const double x = g_.xs[i];
                if (x < area.x + kPortGap || x > area.x + area.w - kPortGap || std::fmod(x, kGrid) != 0) continue;
                const long n = (long)g_.id(i, (size_t)j);
                if (!openRay(n, 3)) continue;                      // (arrives from above)
                goals.push_back({n, 2, 0.2 * std::abs(x - toward.first)});
            }
        std::vector<Pt> pts = search(starts, goals);
        if (pts.size() < 2) { S.trunk.clear(); return false; }
        S.trunk = pts;
        used.push_back(pts.front());
        return true;
    }

    Grid g_;

private:
    IsaLayout& L_;
    const IsaEnds& ends_;
};

std::string num(double v) {
    char b[32];
    if (std::abs(v - std::round(v)) < 1e-9) std::snprintf(b, sizeof b, "%.0f", v);
    else std::snprintf(b, sizeof b, "%g", v);
    return b;
}

// Grow the canvas to hold every box and wire (it never shrinks here).
void growCanvas(IsaLayout& L) {
    double w = L.width, h = L.height;
    for (const IsaBox& b : L.boxes) { w = std::max(w, b.x + b.w + 20); h = std::max(h, b.y + b.h + 20); }
    for (const IsaWire& x : L.wires) for (const Pt& p : x.points) { w = std::max(w, p.first + 20); h = std::max(h, p.second + 20); }
    if (L.devslot.present) {
        const IsaRect a = isaDevslotArea(L);
        w = std::max(w, a.x + a.w + 20);
    }
    L.width = w;
    L.height = h;
}

// Does segment a-b go through the inside of rectangle r?
bool segmentThrough(const Pt& a, const Pt& b, const R& r) {
    const double x0 = std::min(a.first, b.first), x1 = std::max(a.first, b.first), y0 = std::min(a.second, b.second), y1 = std::max(a.second, b.second);
    if (std::abs(a.second - b.second) < 1e-6) return a.second > r.y0 + 1e-6 && a.second < r.y1 - 1e-6 && x1 > r.x0 + 1e-6 && x0 < r.x1 - 1e-6;
    if (std::abs(a.first - b.first) < 1e-6) return a.first > r.x0 + 1e-6 && a.first < r.x1 - 1e-6 && y1 > r.y0 + 1e-6 && y0 < r.y1 - 1e-6;
    return overlaps({x0, y0, x1, y1}, r);
}

}  // namespace

// ---- public -------------------------------------------------------------------------------------------------------------------------------
IsaRect isaDevslotArea(const IsaLayout& L) {
    const IsaDevSlot& S = L.devslot;
    if (!S.present) return {};
    const int cols = std::max(1, S.cols);
    const int rows = (IsaDevSlot::kMaxCards + cols - 1) / cols;
    IsaRect r;
    r.x = S.x;
    r.y = S.y - IsaDevSlot::kBusAbove - 22;                  // the caption over the bus
    r.w = (double)cols * (S.w + IsaDevSlot::kGap) - IsaDevSlot::kGap;
    r.h = S.y + (double)rows * (S.h + IsaDevSlot::kGap) - IsaDevSlot::kGap - r.y;
    return r;
}
double isaDevslotBusY(const IsaLayout& L) { return L.devslot.y - IsaDevSlot::kBusAbove; }

IsaEnds isaWireEnds(const IsaLayout& L) {
    IsaEnds out;
    auto boxEnd = [&](const Pt& p, const Pt& next, IsaEnd& e) {
        for (const IsaBox& b : L.boxes) {
            const char s = sideOf(b, p, next);
            if (s) { e.kind = IsaEnd::Box; e.id = b.id; e.side = s; return true; }
        }
        return false;
    };
    for (const IsaWire& w : L.wires) {
        if (w.points.size() < 2) continue;
        IsaWireEnds we;
        const Pt a = w.points.front(), a1 = w.points[1], b = w.points.back(), b1 = w.points[w.points.size() - 2];
        we.from.x = a.first; we.from.y = a.second;
        we.to.x = b.first; we.to.y = b.second;
        if (!boxEnd(a, a1, we.from)) {
            // a branch: it leaves a wire that passes through here or ends here
            for (const IsaWire& o : L.wires) {
                if (o.id == w.id || o.points.size() < 2) continue;
                const bool endsHere = near(o.points.back().first, a.first) && near(o.points.back().second, a.second);
                if (endsHere || interiorOfPolyline(a, o.points)) { we.from.kind = IsaEnd::Wire; we.from.id = o.id; break; }
            }
        }
        if (!boxEnd(b, b1, we.to)) {
            for (const IsaWire& o : L.wires) {                      // it joins a wire that passes through here
                if (o.id == w.id || o.points.size() < 2) continue;
                if (interiorOfPolyline(b, o.points)) { we.to.kind = IsaEnd::Wire; we.to.id = o.id; break; }
            }
            if (we.to.kind == IsaEnd::Point)
                for (const IsaWire& o : L.wires) {                  // branches leave its end: a junction
                    if (o.id == w.id || o.points.size() < 2) continue;
                    if (near(o.points.front().first, b.first) && near(o.points.front().second, b.second)) { we.to.kind = IsaEnd::Junction; break; }
                }
        }
        out[w.id] = we;
    }
    return out;
}

std::vector<std::string> routeIsaWires(IsaLayout& L, const IsaEnds& ends, std::vector<std::string> ids) {
    std::vector<std::string> failed;
    // parents first: a wire waits for the wire its ends hang on when that one is routed too
    std::set<std::string> want(ids.begin(), ids.end());
    bool trunk = want.erase("#trunk") > 0;
    std::vector<std::string> order;
    std::set<std::string> placed;
    for (size_t guard = 0; order.size() < want.size() && guard <= want.size(); guard++)
        for (const IsaWire& w : L.wires) {
            if (!want.count(w.id) || placed.count(w.id)) continue;
            const auto e = ends.find(w.id);
            bool ready = true;
            if (e != ends.end())
                for (const IsaEnd* x : {&e->second.from, &e->second.to})
                    if (x->kind == IsaEnd::Wire && want.count(x->id) && !placed.count(x->id)) ready = false;
            if (ready || guard == want.size()) { order.push_back(w.id); placed.insert(w.id); }
        }
    Router r(L, ends);
    std::vector<Pt> extra;
    r.buildGrid(extra);
    std::set<std::string> rerouting(order.begin(), order.end());
    if (trunk) rerouting.insert("#trunk");
    std::vector<Pt> used = r.usedPorts(rerouting);
    for (const std::string& id : order) {
        if (!r.route(id, used)) failed.push_back(id);          // (a new course lies on lines of the grid: no need to build it again)
    }
    if (trunk && !r.routeTrunk(used)) failed.push_back("#trunk");
    growCanvas(L);
    return failed;
}

std::vector<std::string> routeAllIsaWires(IsaLayout& L, const IsaEnds& ends) {
    std::vector<std::string> ids;
    for (const IsaWire& w : L.wires) ids.push_back(w.id);
    if (L.devslot.present && !L.devslot.from.empty()) ids.push_back("#trunk");
    return routeIsaWires(L, ends, ids);
}

IsaPositions isaPositionsOf(const IsaLayout& L) {
    IsaPositions p;
    for (const IsaBox& b : L.boxes) p[b.id] = {b.x, b.y};
    if (L.devslot.present) p["devslot"] = {L.devslot.x, L.devslot.y};
    return p;
}

std::string formatIsaPositions(const IsaPositions& p) {
    std::string s;
    for (const auto& kv : p) s += (s.empty() ? "" : ";") + kv.first + "=" + num(kv.second.first) + "," + num(kv.second.second);
    return s;
}

bool parseIsaPositions(const std::string& text, IsaPositions& out) {
    IsaPositions p;
    std::stringstream in(text);
    for (std::string item; std::getline(in, item, ';');) {
        if (item.empty()) continue;
        const size_t eq = item.find('='), comma = item.find(',', eq == std::string::npos ? 0 : eq);
        if (eq == std::string::npos || eq == 0 || comma == std::string::npos) return false;
        char* e1 = nullptr;
        char* e2 = nullptr;
        const std::string xs = item.substr(eq + 1, comma - eq - 1), ys = item.substr(comma + 1);
        const double x = std::strtod(xs.c_str(), &e1), y = std::strtod(ys.c_str(), &e2);
        if (xs.empty() || ys.empty() || *e1 || *e2) return false;
        p[item.substr(0, eq)] = {x, y};
    }
    out = p;
    return true;
}

std::vector<std::string> isaWiresTouching(const IsaLayout& L, const IsaEnds& ends, const std::set<std::string>& moved) {
    std::set<std::string> touch;
    std::vector<R> rects;
    for (const IsaBox& b : L.boxes) if (moved.count(b.id)) rects.push_back(grow(rectOf(b), kMargin - 1));
    if (moved.count("devslot") && L.devslot.present) {
        const IsaRect a = isaDevslotArea(L);
        rects.push_back(grow({a.x, a.y, a.x + a.w, a.y + a.h}, kMargin - 1));
    }
    for (const IsaWire& w : L.wires) {
        const auto e = ends.find(w.id);
        if (e != ends.end())
            for (const IsaEnd* x : {&e->second.from, &e->second.to})
                if (x->kind == IsaEnd::Box && moved.count(x->id)) touch.insert(w.id);
        for (size_t k = 0; k + 1 < w.points.size(); k++)               // a moved box now covers it
            for (const R& r : rects) if (segmentThrough(w.points[k], w.points[k + 1], r)) touch.insert(w.id);
    }
    // a junction's trunk heads for the box of its first branch: that box moving moves the trunk's course too
    for (const IsaWire& w : L.wires) {
        const auto e = ends.find(w.id);
        if (e == ends.end() || e->second.to.kind != IsaEnd::Junction) continue;
        for (const IsaWire& c : L.wires) {
            const auto ce = ends.find(c.id);
            if (ce != ends.end() && ce->second.from.kind == IsaEnd::Wire && ce->second.from.id == w.id) {
                if (ce->second.to.kind == IsaEnd::Box && moved.count(ce->second.to.id)) touch.insert(w.id);
                break;
            }
        }
    }
    for (bool grew = true; grew;) {                                    // branches of a wire routed again
        grew = false;
        for (const auto& kv : ends)
            for (const IsaEnd* x : {&kv.second.from, &kv.second.to})
                if (x->kind == IsaEnd::Wire && touch.count(x->id) && !touch.count(kv.first)) { touch.insert(kv.first); grew = true; }
    }
    std::vector<std::string> out;
    for (const IsaWire& w : L.wires) if (touch.count(w.id)) out.push_back(w.id);
    const IsaDevSlot& S = L.devslot;
    if (S.present && !S.from.empty()) {
        bool t = moved.count(S.from) || moved.count("devslot");
        const std::vector<Pt> course = S.trunk.size() >= 2 ? S.trunk : std::vector<Pt>();
        for (size_t k = 0; k + 1 < course.size(); k++)
            for (const R& r : rects) if (segmentThrough(course[k], course[k + 1], r)) t = true;
        if (S.trunk.empty())                                           // the straight line down: covered?
            if (const IsaBox* b = L.box(S.from)) {
                const Pt a(b->x + b->w / 2, b->y + b->h), z(b->x + b->w / 2, isaDevslotBusY(L));
                for (const R& r : rects) if (segmentThrough(a, z, r)) t = true;
            }
        if (t) out.push_back("#trunk");
    }
    return out;
}

std::vector<std::string> applyIsaPositions(IsaLayout& L, const IsaEnds& ends, const IsaPositions& p) {
    std::set<std::string> moved;
    for (IsaBox& b : L.boxes) {
        const auto it = p.find(b.id);
        if (it == p.end() || (std::abs(it->second.first - b.x) < 1e-6 && std::abs(it->second.second - b.y) < 1e-6)) continue;
        b.x = it->second.first;
        b.y = it->second.second;
        moved.insert(b.id);
    }
    const auto d = p.find("devslot");
    if (d != p.end() && L.devslot.present && (std::abs(d->second.first - L.devslot.x) > 1e-6 || std::abs(d->second.second - L.devslot.y) > 1e-6)) {
        L.devslot.x = d->second.first;
        L.devslot.y = d->second.second;
        moved.insert("devslot");
    }
    if (moved.empty()) return {};
    return routeIsaWires(L, ends, isaWiresTouching(L, ends, moved));
}

bool isaPlacementOk(const IsaLayout& L, const std::string& id, double x, double y, double gap) {
    if (x < 0 || y < 0) return false;
    R me;
    if (id == "devslot") {
        if (!L.devslot.present) return false;
        IsaLayout c = L;
        c.devslot.x = x;
        c.devslot.y = y;
        const IsaRect a = isaDevslotArea(c);
        if (a.y < 0) return false;
        me = {a.x, a.y, a.x + a.w, a.y + a.h};
    } else {
        const IsaBox* b = L.box(id);
        if (!b) return false;
        me = {x, y, x + b->w, y + b->h};
    }
    const R g = grow(me, gap - 1e-6);
    for (const IsaBox& o : L.boxes) if (o.id != id && overlaps(g, rectOf(o))) return false;
    if (id != "devslot" && L.devslot.present) {
        const IsaRect a = isaDevslotArea(L);
        if (overlaps(g, {a.x, a.y, a.x + a.w, a.y + a.h})) return false;
    }
    return true;
}

std::map<std::string, IsaRect> isaLabelPlaces(const IsaLayout& L) {
    std::map<std::string, IsaRect> out;
    std::vector<R> taken;
    for (const IsaBox& b : L.boxes) taken.push_back(rectOf(b));
    for (const IsaWire& w : L.wires) {
        if (w.label.empty() || w.points.size() < 2) continue;
        std::vector<size_t> segs;
        for (size_t i = 0; i + 1 < w.points.size(); i++) segs.push_back(i);
        auto len = [&](size_t i) { return std::abs(w.points[i + 1].first - w.points[i].first) + std::abs(w.points[i + 1].second - w.points[i].second); };
        std::stable_sort(segs.begin(), segs.end(), [&](size_t a, size_t b) { return len(a) > len(b); });
        const double tw = 5.5 * (double)w.label.size() + 2, th = 12;          // (10 px text)
        for (size_t i : segs) {
            const bool horizontal = std::abs(w.points[i + 1].second - w.points[i].second) < 1;
            if (len(i) < (horizontal ? 90 : 34)) continue;
            // the middle first (where it always was), then further along the segment in steps of 5 %, then (a vertical one) on its left
            bool done = false;
            for (int side = 0; side < (horizontal ? 1 : 2) && !done; side++)
                for (int step = 0; step <= 16; step++) {                       // 0.5, 0.45, 0.55, 0.4, 0.6 ... 0.1, 0.9
                    const double t = 0.5 + (step % 2 ? -1 : 1) * 0.05 * (double)((step + 1) / 2);
                    const double mx = w.points[i].first + t * (w.points[i + 1].first - w.points[i].first), my = w.points[i].second + t * (w.points[i + 1].second - w.points[i].second);
                    const double x0 = side == 0 ? mx + 3 : mx - 3 - tw;
                    const R r{x0, my - 14, x0 + tw, my - 14 + th};
                    bool free = true;
                    for (const R& k : taken) if (overlaps(r, k)) free = false;
                    for (const IsaWire& o : L.wires)                                // nor over a line (another wire, or another segment of its own)
                        for (size_t k = 0; free && k + 1 < o.points.size(); k++) {
                            if (&o == &w && k == i) continue;
                            const R seg{std::min(o.points[k].first, o.points[k + 1].first) - 2, std::min(o.points[k].second, o.points[k + 1].second) - 2,
                                        std::max(o.points[k].first, o.points[k + 1].first) + 2, std::max(o.points[k].second, o.points[k + 1].second) + 2};
                            if (overlaps(r, seg)) free = false;
                        }
                    for (size_t k = 0; free && k + 1 < L.devslot.trunk.size(); k++) {
                        const auto& a = L.devslot.trunk[k];
                        const auto& b = L.devslot.trunk[k + 1];
                        if (overlaps(r, {std::min(a.first, b.first) - 2, std::min(a.second, b.second) - 2, std::max(a.first, b.first) + 2, std::max(a.second, b.second) + 2})) free = false;
                    }
                    if (!free) continue;
                    out[w.id] = {r.x0, r.y0, tw, th};
                    taken.push_back(r);
                    done = true;
                    break;
                }
            if (done) break;
        }
    }
    return out;
}

std::vector<std::string> isaWireProblems(const IsaLayout& L, const IsaEnds& ends) {
    std::vector<std::string> out;
    for (const IsaWire& w : L.wires) {
        for (size_t k = 0; k + 1 < w.points.size(); k++) {
            const Pt a = w.points[k], b = w.points[k + 1];
            if (std::abs(a.first - b.first) > 1e-6 && std::abs(a.second - b.second) > 1e-6) out.push_back(w.id + ": a slanted segment");
            for (const IsaBox& x : L.boxes)
                if (segmentThrough(a, b, rectOf(x))) out.push_back(w.id + ": through box " + x.id);
        }
        const auto e = ends.find(w.id);
        if (e == ends.end() || w.points.size() < 2) continue;
        auto check = [&](const IsaEnd& end, const Pt& p, const Pt& next, const char* which) {
            if (end.kind == IsaEnd::Box) {
                const IsaBox* b = L.box(end.id);
                if (!b || !sideOf(*b, p, next)) out.push_back(w.id + ": its " + which + " is not on box " + end.id);
            } else if (end.kind == IsaEnd::Wire) {
                const IsaWire* o = L.wire(end.id);
                if (!o || !onPolyline(p, o->points)) out.push_back(w.id + ": its " + which + " is not on wire " + end.id);
            }
        };
        check(e->second.from, w.points.front(), w.points[1], "start");
        check(e->second.to, w.points.back(), w.points[w.points.size() - 2], "end");
    }
    for (size_t k = 0; k + 1 < L.devslot.trunk.size(); k++)
        for (const IsaBox& x : L.boxes)
            if (segmentThrough(L.devslot.trunk[k], L.devslot.trunk[k + 1], rectOf(x))) out.push_back("devslot trunk: through box " + x.id);
    return out;
}

namespace {
std::string courseText(const std::vector<Pt>& pts) {
    std::string t;
    for (const Pt& p : pts) t += (t.empty() ? "" : "/") + num(p.first) + "," + num(p.second);
    return t;
}
bool parseCourse(const std::string& t, std::vector<Pt>& out) {
    out.clear();
    std::stringstream in(t);
    for (std::string pt; std::getline(in, pt, '/');) {
        const size_t c = pt.find(',');
        if (c == std::string::npos) return false;
        char* e1 = nullptr;
        char* e2 = nullptr;
        const std::string a = pt.substr(0, c), b = pt.substr(c + 1);
        const double x = std::strtod(a.c_str(), &e1), y = std::strtod(b.c_str(), &e2);
        if (a.empty() || b.empty() || *e1 || *e2) return false;
        out.push_back({x, y});
    }
    return true;
}
}  // namespace

std::string formatIsaEdits(const IsaLayout& base, const IsaLayout& now) {
    std::string s;
    auto add = [&](const std::string& item) { s += (s.empty() ? "" : ";") + item; };
    for (const IsaBox& b : now.boxes) {
        const IsaBox* o = base.box(b.id);
        if (o && (o->x != b.x || o->y != b.y)) add("b:" + b.id + "=" + num(b.x) + "," + num(b.y));
    }
    for (const IsaWire& w : now.wires) {
        const IsaWire* o = base.wire(w.id);
        if (o && o->points != w.points) add("w:" + w.id + "=" + courseText(w.points));
    }
    if (now.devslot.present && base.devslot.present) {
        if (now.devslot.x != base.devslot.x || now.devslot.y != base.devslot.y) add("d=" + num(now.devslot.x) + "," + num(now.devslot.y));
        if (now.devslot.trunk != base.devslot.trunk) add("t=" + (now.devslot.trunk.empty() ? std::string("-") : courseText(now.devslot.trunk)));
    }
    return s;
}

bool restoreIsaEdits(IsaLayout& L, const IsaEnds& ends, const std::string& text) {
    IsaLayout R = L;
    std::set<std::string> moved;
    std::stringstream in(text);
    for (std::string item; std::getline(in, item, ';');) {
        if (item.empty()) continue;
        const size_t eq = item.find('=');
        if (eq == std::string::npos) return false;
        const std::string k = item.substr(0, eq), v = item.substr(eq + 1);
        std::vector<Pt> pts;
        if (k.compare(0, 2, "b:") == 0 || k == "d") {
            if (!parseCourse(v, pts) || pts.size() != 1) return false;
            if (k == "d") {
                if (!R.devslot.present) continue;
                R.devslot.x = pts[0].first;
                R.devslot.y = pts[0].second;
                moved.insert("devslot");
            } else {
                for (IsaBox& b : R.boxes)
                    if (b.id == k.substr(2)) { b.x = pts[0].first; b.y = pts[0].second; moved.insert(b.id); }
            }
        } else if (k.compare(0, 2, "w:") == 0) {
            if (!parseCourse(v, pts) || pts.size() < 2) return false;
            for (IsaWire& w : R.wires) if (w.id == k.substr(2)) w.points = pts;      // (a wire the base no longer has: dropped)
        } else if (k == "t") {
            if (v == "-") R.devslot.trunk.clear();
            else if (!parseCourse(v, pts) || pts.size() < 2) return false;
            else R.devslot.trunk = pts;
        } else return false;
    }
    // what does not fit any more is routed again
    std::set<std::string> redo;
    for (const std::string& p : isaWireProblems(R, ends)) {
        if (p.compare(0, 13, "devslot trunk") == 0) redo.insert("#trunk");
        else redo.insert(p.substr(0, p.find(':')));
    }
    if (!moved.empty())
        for (const std::string& id : isaWiresTouching(R, ends, moved)) {
            const IsaWire* w = R.wire(id);
            const IsaWire* b = L.wire(id);
            if (id == "#trunk" ? R.devslot.trunk == L.devslot.trunk : (w && b && w->points == b->points)) redo.insert(id);   // (moved, but no course saved)
        }
    if (!redo.empty()) routeIsaWires(R, ends, std::vector<std::string>(redo.begin(), redo.end()));
    growCanvas(R);
    L = R;
    return true;
}

namespace {
std::string quote(const std::string& s) { return "\"" + s + "\""; }
std::string sourceText(const IsaSource& s) {
    const char* d = s.domain == 1 ? "peri" : "main";
    switch (s.kind) {
    case IsaSource::Pc: return std::string("pc ") + d;
    case IsaSource::Instr: return std::string("instr ") + d;
    case IsaSource::Count: return std::string("count ") + d;
    case IsaSource::Fault: return std::string("fault ") + d;
    case IsaSource::Cycle: return "cycle";
    case IsaSource::Region: return "region " + s.name + " " + std::to_string(s.from) + ".." + std::to_string(s.to);
    case IsaSource::Signal: return "signal " + s.name;
    case IsaSource::Flag: return "flag " + s.name;
    case IsaSource::Csrn: return "csrn " + std::to_string(s.from);
    case IsaSource::Text: return "text " + quote(s.text);
    }
    return "text \"\"";
}
}  // namespace

std::string formatIsaLayout(const IsaLayout& L) {
    std::ostringstream o;
    o << "# ISA Top layout (docs/SIM_VISUAL_DESIGN.md S4; format: AssemblyCoreIDE/services/isa_layout.h)\n";
    o << "canvas " << num(L.width) << " " << num(L.height) << "\n\n";
    for (const IsaBox& b : L.boxes) {
        o << "box " << b.id << " " << num(b.x) << " " << num(b.y) << " " << num(b.w) << " " << num(b.h) << " " << b.kind << " " << quote(b.title);
        if (b.domain >= 0) o << " domain=" << (b.domain == 1 ? "peri" : "main");
        if (!b.target.empty()) o << " target=" << b.target;
        if (!b.help.empty()) o << " help=" << quote(b.help);
        if (!b.params.empty()) {
            std::string ps;
            for (const std::string& k : b.params) ps += (ps.empty() ? "" : " ") + k;
            o << " params=" << quote(ps);
        }
        o << "\n";
        for (const IsaRow& r : b.rows) o << "row " << b.id << " " << quote(r.label) << " " << sourceText(r.src) << "\n";
    }
    o << "\n";
    for (const IsaWire& w : L.wires) {
        o << "wire " << w.id << " " << quote(w.label);
        for (const Pt& p : w.points) o << " " << num(p.first) << "," << num(p.second);
        o << "\n";
    }
    o << "\n";
    for (int d = 0; d < 2; d++)
        for (const auto& p : L.paths[(size_t)d]) {
            o << "path " << (d == 0 ? "main " : "peri ") << p.first << " =";
            for (const std::string& id : p.second) o << " " << id;
            o << "\n";
        }
    for (int d = 0; d < 2; d++)
        for (const auto& p : L.touches[(size_t)d]) {
            o << "touch " << (d == 0 ? "main " : "peri ") << p.first << " =";
            for (const std::string& id : p.second) o << " " << id;
            o << "\n";
        }
    const IsaDevSlot& S = L.devslot;
    if (S.present) {
        o << "\ndevslot " << num(S.x) << " " << num(S.y) << " " << num(S.w) << " " << num(S.h) << " cols=" << S.cols;
        if (!S.from.empty()) o << " from=" << S.from;
        if (S.trunk.size() >= 2) {
            o << " trunk=";
            for (size_t i = 0; i < S.trunk.size(); i++) o << (i ? "/" : "") << num(S.trunk[i].first) << "," << num(S.trunk[i].second);
        }
        if (!S.caption.empty()) o << " " << quote(S.caption);
        o << "\n";
    }
    return o.str();
}

}  // namespace acide
