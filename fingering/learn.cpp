// Learns how to finger from the fingers printed in scores.txt, and writes ../Source/FingerWeights.h. See README.md.
// The model scores the fingers of each chord, of each chord with the one before, and with the one before that
// (a second order conditional random field). It starts from the hand-written costs in Source/Fingering.h.
// Table names: A = from the chord before, S = from two chords before, Held = keys still down, C = within a chord,
// U = one note, W4/W8 = height among 4 or 8 chords either side, Tri = which way three notes go, Base = hand-written costs.
#include "../Source/Fingering.h"
#include <cstdio>
#include <cstring>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <atomic>
using V = std::vector<double>;
struct Piece
{
    std::string id, title;
    std::vector<Note> notes;
    std::vector<double> spb;
};
struct Cfg
{
    double l2 = 15, lr = 0.05;
    int iters = 80;
    bool second = true, triple = true, held = true, base = true;
    double pw = 0.25;
    int threads = (int)std::max (1u, std::thread::hardware_concurrency());
} cfg;

// ---- tables of weights, each [context][f][g] ----
enum
{
    AInt,
    ASpeed,
    ABlack,
    SInt,
    SSpeed,
    Held,
    HeldSame,
    CInt,
    CBlack,
    UBlack,
    USpeed,
    UPos,
    W4,
    W8,
    Tri,
    Base,
    Kinds
};
static const int contexts[Kinds]{29, 44, 12, 29, 22, 35, 2, 18, 4, 2, 4, 25, 64, 64, 18, 1};
static int offs[Kinds + 1];
static int size (int k)
{
    return k == Tri ? 216 : k == Base ? 1 : k >= UBlack && k <= W8 ? 6 : 36;
}
static void setup()
{
    offs[0] = 0;
    for (int k = 0; k < Kinds; ++k)
        offs[k + 1] = offs[k] + contexts[k] * size (k);
}
static int at (int k, int ctx)
{
    return offs[k] + ctx * size (k);
}
static int coarse (int d)
{
    const int a = std::abs (d);
    const int b = a == 0 ? 0 : a <= 2 ? 1 : a <= 4 ? 2 : a <= 7 ? 3 : a <= 12 ? 4 : 5;
    return 5 + (d < 0 ? -b : b);
}
static int clampi (int d, int m)
{
    return std::max (-m, std::min (m, d)) + m;
}
static int speedOf (double s)
{
    return s < 0.17 ? 0 : s < 0.33 ? 1 : s < 0.8 ? 2 : 3;
}
static int dir3 (int d)
{
    return d < 0 ? 0 : d == 0 ? 1 : 2;
}

struct PairF
{
    int i, j;
    int base[5];
    int n;
    double w;
};
struct Ch
{
    std::vector<int> pitch, label;
    std::vector<double> end;
    std::vector<size_t> src;
    double start, spb;
    std::vector<std::vector<int>> opts;
    std::vector<char> ok; // options, and which agree with the labels
    std::vector<PairF> adj, skip, own;
    std::vector<std::vector<int>> uni;
    V ownBase, adjBase;
    int tri = -1;
};
struct Seq
{
    std::vector<Ch> c;
    int hand, piece;
    int labels = 0;
};
static double whiteOf (int hand, int p)
{
    return (hand ? -1 : 1) * whitePosition (p);
}
static bool anyOf (const Ch& c)
{
    for (int l : c.label)
        if (l)
            return true;
    return false;
}

static void features (Seq& s)
{
    static const FingerCosts slow, fast = FingerCosts::fast();
    const int h = s.hand, dir = h ? -1 : 1;
    for (size_t t = 0; t < s.c.size(); ++t)
    {
        auto& c = s.c[t];
        const int n = (int)c.pitch.size();
        for (int m = 0; m < 32; ++m)
        {
            std::vector<int> o;
            for (int f = 0; f < 5; ++f)
                if (m >> f & 1)
                    o.push_back (f + 1);
            if ((int)o.size() == n)
                c.opts.push_back (o);
        }
        std::sort (c.opts.begin(), c.opts.end());
        bool any = false;
        for (auto& o : c.opts)
        {
            bool k = true;
            for (int i = 0; i < n; ++i)
                k &= !c.label[i] || c.label[i] == o[i];
            c.ok.push_back (k);
            any |= k;
        }
        if (!any)
        {
            std::fill (c.ok.begin(), c.ok.end(), 1);
            std::fill (c.label.begin(), c.label.end(), 0);
        }
        const double sec = t ? (c.start - s.c[t - 1].start) * c.spb : 9;
        const int sp = speedOf (sec);
        const auto& mv = sec < 0.33 ? fast : slow;
        for (int i = 0; i < n; ++i)
            c.uni.push_back ({at (UBlack, isBlackKey (c.pitch[i])), at (USpeed, sp), at (UPos, (n - 1) * 5 + i)});
        for (int k = 0; k < 2; ++k)
        {
            const int R = 4 << k;
            double lo = 1e9, hi = -1e9;
            for (int x = std::max (0, (int)t - R); x <= std::min ((int)s.c.size() - 1, (int)t + R); ++x)
                for (int p : s.c[(size_t)x].pitch)
                    lo = std::min (lo, whiteOf (h, p)), hi = std::max (hi, whiteOf (h, p));
            for (int i = 0; i < n; ++i)
            {
                const double y = whiteOf (h, c.pitch[i]);
                c.uni[i].push_back (
                    at (W4 + k, std::min (7, (int)std::floor (y - lo + 0.5)) * 8 + std::min (7, (int)std::floor (hi - y + 0.5))));
            }
        }
        for (int i = 0; i < n; ++i)
            for (int j = i + 1; j < n; ++j)
                c.own.push_back ({i,
                                  j,
                                  {at (CInt, std::min (17, dir * (c.pitch[j] - c.pitch[i]))),
                                   at (CBlack, isBlackKey (c.pitch[i]) * 2 + isBlackKey (c.pitch[j]))},
                                  2,
                                  1});
        auto thumb = [&] (const Ch& q, const std::vector<int>& o)
        {
            double r = 0;
            for (size_t i = 0; i < o.size(); ++i)
                r += (whiteOf (h, q.pitch[i]) - (o[i] - 1)) / o.size();
            return r;
        };
        for (auto& o : c.opts)
        {
            double v = 0;
            for (int i = 0; i < n; ++i)
            {
                if ((o[i] == 1 || o[i] == 5) && isBlackKey (c.pitch[i]))
                    v += slow.thumbOnBlack;
                if (o[i] == 4)
                    v += slow.fourth;
                for (int j = i + 1; j < n; ++j)
                    v += fingerPairCost (o[i], whiteOf (h, c.pitch[i]), o[j], whiteOf (h, c.pitch[j]), slow);
            }
            c.ownBase.push_back (v);
        }
        if (t)
        {
            auto& p = s.c[t - 1];
            const int m = (int)p.pitch.size();
            const double w = 1.0 / std::max (n, m);
            for (int i = 0; i < m; ++i)
                for (int j = 0; j < n; ++j)
                {
                    const int d = dir * (c.pitch[j] - p.pitch[i]);
                    PairF f{i,
                            j,
                            {at (AInt, clampi (d, 14)), at (ASpeed, sp * 11 + coarse (d)),
                             at (ABlack, dir3 (d) * 4 + isBlackKey (p.pitch[i]) * 2 + isBlackKey (c.pitch[j]))},
                            3,
                            w};
                    c.adj.push_back (f);
                    if (cfg.held && p.end[i] > c.start + 0.1)
                        c.adj.push_back ({i, j, {at (Held, clampi (d, 17)), at (HeldSame, d == 0)}, 2, 1});
                }
            for (auto& a : p.opts)
                for (auto& b : c.opts)
                {
                    double tr = 0;
                    for (int i = 0; i < m; ++i)
                        for (int j = 0; j < n; ++j)
                            tr += fingerPairCost (a[i], whiteOf (h, p.pitch[i]), b[j], whiteOf (h, c.pitch[j]), mv);
                    c.adjBase.push_back (
                        tr / (m * n) +
                        mv.shift * std::min (mv.mostShift, std::max (0.0, std::abs (thumb (c, b) - thumb (p, a)) - 0.5)));
                }
        }
        if (t > 1)
        {
            auto& p = s.c[t - 2];
            const int m = (int)p.pitch.size();
            const double w = 1.0 / std::max (n, m);
            const bool quick = (c.start - p.start) * c.spb < 0.66;
            for (int i = 0; i < m; ++i)
                for (int j = 0; j < n; ++j)
                {
                    const int d = dir * (c.pitch[j] - p.pitch[i]);
                    c.skip.push_back ({i, j, {at (SInt, clampi (d, 14)), at (SSpeed, quick * 11 + coarse (d))}, 2, w});
                    if (cfg.held && p.end[i] > c.start + 0.1)
                        c.skip.push_back ({i, j, {at (Held, clampi (d, 17)), at (HeldSame, d == 0)}, 2, 1});
                }
            auto& q = s.c[t - 1];
            c.tri = at (Tri, dir3 (dir * (q.pitch.back() - p.pitch.back())) * 6 +
                                 dir3 (dir * (c.pitch.back() - q.pitch.back())) * 2 + isBlackKey (q.pitch.back()));
        }
    }
}
struct Scores
{
    std::vector<V> u, a, s;
}; // log scores: own+adjacent [prev*n+cur], skip
static Scores score (const Seq& q, const V& w)
{
    Scores r;
    const size_t T = q.c.size();
    r.u.resize (T);
    r.a.resize (T);
    r.s.resize (T);
    const double b = w[offs[Base]];
    for (size_t t = 0; t < T; ++t)
    {
        auto& c = q.c[t];
        const size_t n = c.opts.size();
        for (size_t k = 0; k < n; ++k)
        {
            auto& o = c.opts[k];
            double v = -b * c.ownBase[k];
            for (size_t i = 0; i < o.size(); ++i)
                for (int x : c.uni[i])
                    v += w[x + o[i]];
            for (auto& p : c.own)
                for (int x = 0; x < p.n; ++x)
                    v += w[p.base[x] + o[p.i] * 6 + o[p.j]];
            r.u[t].push_back (v);
        }
        auto pairs = [&] (const std::vector<PairF>& fs, const Ch& prev, V& out)
        {
            for (auto& a : prev.opts)
                for (auto& o : c.opts)
                {
                    double v = 0;
                    for (auto& p : fs)
                    {
                        double z = 0;
                        for (int x = 0; x < p.n; ++x)
                            z += w[p.base[x] + a[p.i] * 6 + o[p.j]];
                        v += z * p.w;
                    }
                    out.push_back (v);
                }
        };
        if (t)
        {
            pairs (c.adj, q.c[t - 1], r.a[t]);
            for (size_t k = 0; k < r.a[t].size(); ++k)
                r.a[t][k] -= b * c.adjBase[k];
        }
        if (t > 1 && cfg.second)
            pairs (c.skip, q.c[t - 2], r.s[t]);
    }
    return r;
}
static double tri (const Seq& q, const V& w, size_t t, size_t a, size_t b, size_t c)
{
    return cfg.triple ? w[q.c[t].tri + q.c[t - 2].opts[a].back() * 36 + q.c[t - 1].opts[b].back() * 6 + q.c[t].opts[c].back()]
                      : 0;
}
// adds sign * expected features to g and returns log Z
static double inside (const Seq& q, const V& w, const Scores& sc, bool fixed, double sign, V& g)
{
    const size_t T = q.c.size();
    auto N = [&] (size_t t) { return q.c[t].opts.size(); };
    auto ok = [&] (size_t t, size_t k) { return !fixed || q.c[t].ok[k]; };
    std::vector<V> al (T), be (T), tr (T);
    double logz = 0;
    if (T < 2)
        return 0;
    auto norm = [] (V& v)
    {
        double m = 0;
        for (double x : v)
            m += x;
        for (double& x : v)
            x /= m;
        return std::log (m);
    };
    al[1].assign (N (0) * N (1), 0);
    double top = -1e9;
    for (size_t a = 0; a < N (0); ++a)
        for (size_t b = 0; b < N (1); ++b)
            if (ok (0, a) && ok (1, b))
                top = std::max (top, sc.u[0][a] + sc.u[1][b] + sc.a[1][a * N (1) + b]);
    for (size_t a = 0; a < N (0); ++a)
        for (size_t b = 0; b < N (1); ++b)
            if (ok (0, a) && ok (1, b))
                al[1][a * N (1) + b] = std::exp (sc.u[0][a] + sc.u[1][b] + sc.a[1][a * N (1) + b] - top);
    logz = top + norm (al[1]);
    for (size_t t = 2; t < T; ++t)
    {
        const size_t A = N (t - 2), B = N (t - 1), C = N (t);
        auto& x = tr[t];
        x.assign (A * B * C, 0);
        double m = -1e9;
        for (size_t a = 0; a < A; ++a)
            for (size_t b = 0; b < B; ++b)
                if (al[t - 1][a * B + b] > 0)
                    for (size_t c = 0; c < C; ++c)
                        if (ok (t, c))
                        {
                            double v =
                                sc.u[t][c] + sc.a[t][b * C + c] + (cfg.second ? sc.s[t][a * C + c] : 0) + tri (q, w, t, a, b, c);
                            x[(a * B + b) * C + c] = v;
                            m = std::max (m, v);
                        }
        al[t].assign (B * C, 0);
        for (size_t a = 0; a < A; ++a)
            for (size_t b = 0; b < B; ++b)
            {
                const double p = al[t - 1][a * B + b];
                for (size_t c = 0; c < C; ++c)
                {
                    auto& v = x[(a * B + b) * C + c];
                    if (p > 0 && ok (t, c))
                    {
                        v = std::exp (v - m);
                        al[t][b * C + c] += p * v;
                    }
                    else
                        v = 0;
                }
            }
        logz += m + norm (al[t]);
    }
    be[T - 1].assign (al[T - 1].size(), 1);
    auto addPair = [&] (const std::vector<PairF>& fs, const std::vector<int>& a, const std::vector<int>& o, double p)
    {
        for (auto& f : fs)
            for (int x = 0; x < f.n; ++x)
                g[f.base[x] + a[f.i] * 6 + o[f.j]] += p * f.w;
    };
    auto addOwn = [&] (size_t t, size_t k, double p)
    {
        auto& c = q.c[t];
        auto& o = c.opts[k];
        for (size_t i = 0; i < o.size(); ++i)
            for (int x : c.uni[i])
                g[x + o[i]] += p;
        addPair (c.own, o, o, p);
        g[offs[Base]] -= p * c.ownBase[k];
    };
    for (size_t t = T - 1; t >= 1; --t)
    {
        const size_t B = N (t - 1), C = N (t);
        double z = 0;
        V m (B * C);
        for (size_t k = 0; k < B * C; ++k)
            z += m[k] = al[t][k] * be[t][k];
        V mc (C, 0);
        for (size_t b = 0; b < B; ++b)
            for (size_t c = 0; c < C; ++c)
            {
                const double p = sign * (m[b * C + c] /= z);
                if (m[b * C + c] < 1e-9)
                    continue;
                mc[c] += p;
                addPair (q.c[t].adj, q.c[t - 1].opts[b], q.c[t].opts[c], p);
                g[offs[Base]] -= p * q.c[t].adjBase[b * C + c];
            }
        for (size_t c = 0; c < C; ++c)
            addOwn (t, c, mc[c]);
        if (t == 1)
        {
            for (size_t b = 0; b < B; ++b)
            {
                double p = 0;
                for (size_t c = 0; c < C; ++c)
                    p += m[b * C + c];
                addOwn (0, b, sign * p);
            }
            break;
        }
        const size_t A = N (t - 2);
        be[t - 1].assign (A * B, 0);
        V sk (A * C, 0);
        double tot = 0;
        auto& x = tr[t];
        for (size_t a = 0; a < A; ++a)
            for (size_t b = 0; b < B; ++b)
            {
                double s = 0;
                for (size_t c = 0; c < C; ++c)
                {
                    const double v = x[(a * B + b) * C + c] * be[t][b * C + c];
                    s += v;
                }
                be[t - 1][a * B + b] = s;
                tot += s * al[t - 1][a * B + b];
            }
        for (size_t a = 0; a < A; ++a)
            for (size_t b = 0; b < B; ++b)
            {
                const double p0 = al[t - 1][a * B + b] / tot;
                if (p0 > 0)
                    for (size_t c = 0; c < C; ++c)
                    {
                        const double p = sign * p0 * x[(a * B + b) * C + c] * be[t][b * C + c];
                        if (p == 0)
                            continue;
                        sk[a * C + c] += p;
                        if (cfg.triple)
                            g[q.c[t].tri + q.c[t - 2].opts[a].back() * 36 + q.c[t - 1].opts[b].back() * 6 +
                              q.c[t].opts[c].back()] += p;
                    }
            }
        if (cfg.second)
            for (size_t a = 0; a < A; ++a)
                for (size_t c = 0; c < C; ++c)
                    if (std::abs (sk[a * C + c]) > 1e-9)
                        addPair (q.c[t].skip, q.c[t - 2].opts[a], q.c[t].opts[c], sk[a * C + c]);
        double mx = 0;
        for (double v : be[t - 1])
            mx = std::max (mx, v);
        for (double& v : be[t - 1])
            v /= mx;
    }
    return logz;
}
static std::vector<int> best (const Seq& q, const V& w)
{
    const auto sc = score (q, w);
    const size_t T = q.c.size();
    auto N = [&] (size_t t) { return q.c[t].opts.size(); };
    std::vector<int> r (T);
    if (T == 1)
    {
        r[0] = (int)(std::max_element (sc.u[0].begin(), sc.u[0].end()) - sc.u[0].begin());
        return r;
    }
    std::vector<V> d (T);
    std::vector<std::vector<int>> bk (T);
    for (size_t a = 0; a < N (0); ++a)
        for (size_t b = 0; b < N (1); ++b)
            d[1].push_back (sc.u[0][a] + sc.u[1][b] + sc.a[1][a * N (1) + b]);
    for (size_t t = 2; t < T; ++t)
    {
        const size_t A = N (t - 2), B = N (t - 1), C = N (t);
        d[t].assign (B * C, -1e18);
        bk[t].assign (B * C, 0);
        for (size_t a = 0; a < A; ++a)
            for (size_t b = 0; b < B; ++b)
                for (size_t c = 0; c < C; ++c)
                {
                    const double v = d[t - 1][a * B + b] + sc.u[t][c] + sc.a[t][b * C + c] +
                                     (cfg.second ? sc.s[t][a * C + c] : 0) + tri (q, w, t, a, b, c);
                    if (v > d[t][b * C + c])
                    {
                        d[t][b * C + c] = v;
                        bk[t][b * C + c] = (int)a;
                    }
                }
    }
    size_t k = std::max_element (d[T - 1].begin(), d[T - 1].end()) - d[T - 1].begin();
    int b = (int)(k / N (T - 1)), c = (int)(k % N (T - 1));
    r[T - 1] = c;
    r[T - 2] = b;
    for (size_t t = T - 1; t >= 2; --t)
    {
        const int a = bk[t][b * N (t) + c];
        r[t - 2] = a;
        c = b;
        b = a;
    }
    return r;
}
// whole = every chord of the piece; otherwise only the stretches near printed fingers
static std::vector<Seq> sequences (const Piece& p, int index, bool whole)
{
    std::vector<Seq> out;
    for (int h = 0; h < 2; ++h)
    {
        Seq s;
        s.hand = h;
        s.piece = index;
        for (size_t i = 0; i < p.notes.size(); ++i)
        {
            auto& n = p.notes[i];
            if (n.hand != h)
                continue;
            if (s.c.empty() || n.start - s.c.back().start > 0.05)
            {
                s.c.push_back ({});
                s.c.back().start = n.start;
                s.c.back().spb = p.spb[i];
            }
            s.c.back().src.push_back (i);
        }
        for (auto& c : s.c)
        {
            const int dir = h ? -1 : 1;
            std::stable_sort (c.src.begin(), c.src.end(),
                              [&] (size_t a, size_t b) { return dir * p.notes[a].pitch < dir * p.notes[b].pitch; });
            if (c.src.size() > 5)
                c.src.resize (5);
            for (auto i : c.src)
            {
                c.pitch.push_back (p.notes[i].pitch);
                c.label.push_back (p.notes[i].printed);
                c.end.push_back (p.notes[i].start + p.notes[i].length);
            }
        }
        if (s.c.empty())
            continue;
        std::vector<Seq> parts;
        if (whole)
            parts.push_back (s);
        else
        {
            const int T = (int)s.c.size(), R = 10;
            int from = -1, to = -1;
            auto cut = [&]
            {
                if (from >= 0)
                {
                    Seq q;
                    q.hand = h;
                    q.piece = index;
                    q.c.assign (s.c.begin() + from, s.c.begin() + to + 1);
                    parts.push_back (q);
                }
            };
            for (int t = 0; t < T; ++t)
                if (anyOf (s.c[t]))
                {
                    const int a = std::max (0, t - R), b = std::min (T - 1, t + R);
                    if (from >= 0 && a <= to + 1)
                        to = b;
                    else
                    {
                        cut();
                        from = a;
                        to = b;
                    }
                }
            cut();
        }
        for (auto& q : parts)
        {
            features (q);
            for (auto& c : q.c)
                for (int l : c.label)
                    q.labels += l > 0;
            if (q.c.size() > 1)
                out.push_back (std::move (q));
        }
    }
    return out;
}
static V start()
{
    V w (offs[Kinds], 0.0);
    w[offs[Base]] = 0.7;
    for (int f = 1; f < 6; ++f)
        for (int g = 1; g < 6; ++g)
            if (cfg.held)
            {
                w[at (HeldSame, 0) + f * 6 + g] = f == g ? -3 : 0;
                w[at (HeldSame, 1) + f * 6 + g] = 0;
            }
    return w;
}
static V train (const std::vector<const Seq*>& qs, const V& weight, int threads)
{
    V w = start();
    const V w0 = w;
    const size_t D = w.size();
    V m (D, 0), v (D, 0);
    std::vector<V> gs ((size_t)threads, V (D));
    for (int it = 1; it <= cfg.iters; ++it)
    {
        std::atomic<size_t> next{0};
        std::vector<double> ll ((size_t)threads, 0);
        auto work = [&] (int id)
        {
            auto& g = gs[(size_t)id];
            std::fill (g.begin(), g.end(), 0);
            V tmp;
            for (size_t i; (i = next++) < qs.size();)
            {
                auto& q = *qs[i];
                const auto sc = score (q, w);
                const double k = weight[(size_t)q.piece];
                ll[(size_t)id] += k * (inside (q, w, sc, true, k, g) - inside (q, w, sc, false, -k, g));
            }
        };
        std::vector<std::thread> th;
        for (int i = 1; i < threads; ++i)
            th.emplace_back (work, i);
        work (0);
        for (auto& t : th)
            t.join();
        const double lr = cfg.lr * (it < cfg.iters / 2 ? 1 : 2.0 * (cfg.iters - it) / cfg.iters + 0.02);
        double L = 0, R = 0;
        for (double x : ll)
            L += x;
        for (size_t d = 0; d < D; ++d)
        {
            double g = 0;
            for (auto& x : gs)
                g += x[d];
            const double pen = d == (size_t)offs[Base] ? 0 : cfg.l2;
            g -= pen * (w[d] - w0[d]);
            R += pen * (w[d] - w0[d]) * (w[d] - w0[d]) / 2;
            m[d] = 0.9 * m[d] + 0.1 * g;
            v[d] = 0.99 * v[d] + 0.01 * g * g;
            w[d] += lr * m[d] / (1 - std::pow (0.9, it)) / (std::sqrt (v[d] / (1 - std::pow (0.99, it))) + 1e-8);
        }
        if ((it % 20 == 0 || it == 1))
            std::printf ("  step %3d  log likelihood %.1f  penalty %.1f  base %.3f\n", it, L, R, w[offs[Base]]),
                std::fflush (stdout);
    }
    return w;
}
struct Got
{
    int right = 0, all = 0;
};
static Got test (const std::vector<Seq>& whole, const V& w)
{
    Got g;
    for (auto& q : whole)
    {
        const auto r = best (q, w);
        for (size_t t = 0; t < r.size(); ++t)
            for (size_t i = 0; i < q.c[t].label.size(); ++i)
                if (int l = q.c[t].label[i])
                {
                    ++g.all;
                    g.right += q.c[t].opts[r[t]][i] == l;
                }
    }
    return g;
}
static std::vector<Piece> load (const char* file)
{
    std::vector<Piece> out;
    std::ifstream f (file);
    std::string l;
    while (std::getline (f, l))
    {
        if (l[0] == 'P')
        {
            Piece p;
            std::istringstream s (l.substr (2));
            s >> p.id;
            std::getline (s, p.title);
            out.push_back (p);
        }
        else
        {
            Note n{};
            double spb;
            if (std::sscanf (l.c_str(), "N %d %lf %lf %d %d %lf", &n.hand, &n.start, &n.length, &n.pitch, &n.printed, &spb) == 6)
            {
                out.back().notes.push_back (n);
                out.back().spb.push_back (spb);
            }
        }
    }
    return out;
}
// Same layout as fingerHand reads: [situation][finger](s), in hundredths
static void write (const V& w)
{
    static const char* names[]{"move",      "moveSpeed", "moveKeys", "skip",  "skipSpeed", "held",   "heldKey", "chord",
                               "chordKeys", "key",       "speed",    "place", "nearby",    "around", "shape"};
    std::ofstream f ("../Source/FingerWeights.h", std::ios::binary);
    f << "// Made by fingering/learn.cpp from fingers printed in public domain scores. Do not edit by hand.\n#pragma once\n\n// "
         "Weights in hundredths: higher suits the fingers better. Each table is a list of [situation][finger](s).\nnamespace "
         "FingerWeights\n{\n";
    for (int k = 0; k < Base; ++k)
    {
        const int fingers = size (k) == 6 ? 1 : size (k) == 36 ? 2 : 3, count = fingers == 1 ? 5 : fingers == 2 ? 25 : 125;
        f << "static const short " << names[k] << "[" << contexts[k] << "][" << count << "] {\n";
        for (int c = 0; c < contexts[k]; ++c)
        {
            for (int i = 0; i < count; ++i)
            {
                int index = 0;
                for (int left = count / 5; left > 0; left /= 5)
                    index = index * 6 + i / left % 5 + 1;
                f << (i ? "," : "{") << std::lround (w[(size_t)(at (k, c) + index)] * 100);
            }
            f << (c + 1 < contexts[k] ? "},\n" : "}\n");
        }
        f << "};\n";
    }
    char line[99];
    std::snprintf (line, sizeof line, "static const double rules = %.3f;      // how much the hand-written costs count\n}\n",
                   w[(size_t)offs[Base]]);
    f << line;
}

int main()
{
    setup();
    std::set<std::string> aside;
    {
        std::ifstream f ("set-aside.txt");
        std::string s;
        while (f >> s)
            aside.insert (s);
    }
    std::vector<Piece> learning, unseen;
    for (auto& p : load ("scores.txt"))
        (aside.count (p.id) ? unseen : learning).push_back (p);

    std::vector<Seq> parts;
    V weight; // of each piece, so that long ones do not decide everything
    for (auto& p : learning)
    {
        int labels = 0;
        for (auto& q : sequences (p, (int)weight.size(), false))
        {
            labels += q.labels;
            parts.push_back (q);
        }
        weight.push_back (std::pow (std::max (1, labels) / 100.0, -cfg.pw));
    }
    for (auto& p : load ("textbook.txt"))
    {
        for (auto& q : sequences (p, (int)weight.size(), false))
            parts.push_back (q);
        weight.push_back (0.5);
    }
    std::vector<const Seq*> all;
    for (auto& q : parts)
        all.push_back (&q);
    const V learned = train (all, weight, cfg.threads);
    write (learned);

    V rules (learned.size(), 0.0); // the hand-written costs alone
    rules[(size_t)offs[Base]] = 1;
    auto report = [&] (const char* name, const std::vector<Piece>& pieces)
    {
        Got a, b;
        for (auto& p : pieces)
        {
            const auto whole = sequences (p, 0, true);
            const auto x = test (whole, rules), y = test (whole, learned);
            a.right += x.right;
            b.right += y.right;
            a.all += x.all;
        }
        std::printf ("%-24s %5d fingers: hand-written costs %.1f%%, learned %.1f%%\n", name, a.all, 100.0 * a.right / a.all,
                     100.0 * b.right / a.all);
    };
    report ("pieces not learned from", unseen);
    report ("simple tunes", load ("tunes.txt"));
}
