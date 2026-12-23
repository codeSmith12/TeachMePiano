// Falling Notes viewer for Max for Live (jsui)
autowatch = 1;
inlets = 1;
outlets = 0;
mgraphics.init();
mgraphics.relative_coords = 0;
mgraphics.autofill = 0;

var song = null, notes = [], cues = [], lo = 36, hi = 96;
var now = 0, playing = 0, beatsPerBar = 4;
var view = 0;            // 0 both, 1 right, 2 left
var lookahead = 6;       // beats visible
var looping = 0;
var buttons = [], task = null, status = "Loading...";
var mine = 0;            // hand(s) you play: 0 none, 1 right, 2 left, 3 both
var muteMine = 0, stepMode = 0, cursor = 0, octave = 0;
var held = {}, score = {hit: 0, wrong: 0, miss: 0}, lastNow = 0, judgeFrom = 0;
var hands = [], savedMute = {};
var pick = [-1, -1];     // track per hand: -1 auto, -2 none, otherwise track number
var midiTracks = [], menu = -1, split = 0;
var showHands = 1, showFingers = 1, groups = [[], []];
var test = null;         // memory test in progress or its result
var swapped = {};        // notes you have clicked over to the other hand
var noteBoxes = [];
var stepId = 0;          // counts Wait-for-me steps, so old key presses don't carry over
var armed = null;        // where Play should start after you pick a spot
var WINDOW = 0.35;       // timing leeway in beats either side
var NAMES = ["C","C#","D","Eb","E","F","F#","G","Ab","A","Bb","B"];
var BLACK = {1:1, 3:1, 6:1, 8:1, 10:1};

function ready() {
    song = new LiveAPI("live_set");
    scan();
    if (task) task.cancel();
    task = new Task(tick, this);
    task.interval = 33;
    task.repeat();
}

function refresh() { if (!song) ready(); else { scan(); mgraphics.redraw(); } }

function num(api, prop) { return Number(api.get(prop)[0]); }

function ids(list) {
    var out = [], i;
    for (i = 0; i + 1 < list.length; i += 2) if (list[i] === "id") out.push(list[i + 1]);
    return out;
}

function clipNotes(id) {
    var c = new LiveAPI("id " + id), out = [];
    if (!num(c, "is_midi_clip") || num(c, "muted")) return out;
    var start = num(c, "start_time"), end = num(c, "end_time");
    var mark = num(c, "start_marker"), loopOn = num(c, "looping");
    var ls = num(c, "loop_start"), le = num(c, "loop_end");
    var raw = c.call("get_notes_extended", 0, 128, 0, 100000);
    var data = JSON.parse(typeof raw === "string" ? raw : raw.join(""));
    var i, n, t, from, to, offset, len = le - ls, pass = 0;
    // first pass runs from the start marker; looped clips then repeat the loop
    from = mark; to = loopOn ? le : mark + (end - start); offset = start - mark;
    while (true) {
        for (i = 0; i < data.notes.length; i++) {
            n = data.notes[i];
            if (n.mute || n.start_time < from || n.start_time >= to) continue;
            t = n.start_time + offset;
            if (t >= end) continue;
            out.push({p: n.pitch, s: t, d: Math.min(n.duration, end - t)});
        }
        if (!loopOn || len <= 0) break;
        offset = start - mark + (le - ls) * pass + (le - ls);
        pass++;
        from = ls; to = le;
        if (ls + offset >= end) break;
    }
    return out;
}

// true when a track holds nearly all the notes of two other tracks (a merged copy)
function isCombined(t, all) {
    var have = {}, i, k, copies = 0;
    for (i = 0; i < t.notes.length; i++) have[t.notes[i].p + "|" + t.notes[i].s] = 1;
    for (k = 0; k < all.length; k++) {
        var o = all[k], same = 0;
        if (o === t || o.notes.length < 20 || o.notes.length >= t.notes.length) continue;
        for (i = 0; i < o.notes.length; i++) if (have[o.notes[i].p + "|" + o.notes[i].s]) same++;
        if (same > o.notes.length * 0.9) copies++;
    }
    return copies >= 2;
}

function scan() {
    var found = [], i, j, k;
    var own = new LiveAPI("this_device canonical_parent").id;
    restoreMutes();
    var count = song.getcount("tracks");
    for (i = 0; i < count; i++) {
        try {
            var tr = new LiveAPI("live_set tracks " + i);
            if (tr.id == own || !num(tr, "has_midi_input")) continue;
            var clips = ids(tr.get("arrangement_clips")), list = [];
            for (j = 0; j < clips.length; j++) list = list.concat(clipNotes(clips[j]));
            if (!list.length) continue;
            var sum = 0;
            for (k = 0; k < list.length; k++) sum += list[k].p;
            found.push({notes: list, avg: sum / list.length, index: i, name: String(tr.get("name")), muted: num(tr, "mute")});
        } catch (e) { post("Falling Notes: skipped track " + i + ": " + e + "\n"); }
    }
    midiTracks = found.slice(0);
    var usable = found.filter(function (t) { return !t.muted; });
    if (usable.length > 2) usable = usable.filter(function (t) { return !isCombined(t, usable); });
    var busy = usable.sort(function (a, b) { return b.notes.length - a.notes.length; }).slice(0, 2);
    busy.sort(function (a, b) { return b.avg - a.avg; });
    var chosen = [null, null], h;
    for (h = 0; h < 2; h++) {
        if (pick[h] === -2) continue;
        for (i = 0; i < found.length; i++) if (found[i].index === pick[h]) chosen[h] = found[i];
        if (chosen[h]) continue;
        pick[h] = -1;
        var other = pick[1 - h];
        for (i = 0; i < busy.length; i++)
            if (busy[i] !== chosen[1 - h] && busy[i].index !== other) { chosen[h] = busy[h] && busy[h].index !== other ? busy[h] : busy[i]; break; }
    }
    // one track for both hands (or only one track at all): split at middle C
    split = 0;
    if (chosen[0] && (chosen[0] === chosen[1] || (usable.length === 1 && pick[1] === -1))) { split = 1; chosen[1] = chosen[0]; }
    restoreMutes();
    hands = [];
    for (h = 0; h < 2; h++) hands.push(chosen[h] ? chosen[h].index : -1);
    applyMutes();
    notes = [];
    lo = 127; hi = 0;
    for (h = 0; h < 2; h++) {
        if (!chosen[h] || (split && h === 1)) continue;
        for (k = 0; k < chosen[h].notes.length; k++) {
            var src = chosen[h].notes[k];
            var n = {p: src.p, s: src.s, d: src.d, h: h};
            notes.push(n);
            lo = Math.min(lo, n.p); hi = Math.max(hi, n.p);
        }
    }
    if (!notes.length) { lo = 48; hi = 72; }
    while (BLACK[lo % 12]) lo--;
    while (BLACK[hi % 12]) hi++;
    notes.sort(function (a, b) { return a.s - b.s; });
    if (split) {
        autoSplit(notes);
        for (i = 0; i < notes.length; i++) notes[i].h = notes[i].auto;
    }
    for (i = 0; i < notes.length; i++)
        if (split && swapped[hands[0] + "|" + notes[i].s + "|" + notes[i].p]) notes[i].h = 1 - notes[i].h;
    fingerHand(0);
    fingerHand(1);

    cues = [];
    var cid = ids(song.get("cue_points"));
    for (i = 0; i < cid.length; i++) {
        var c = new LiveAPI("id " + cid[i]);
        cues.push({t: num(c, "time"), name: String(c.get("name"))});
    }
    cues.sort(function (a, b) { return a.t - b.t; });
    beatsPerBar = num(song, "signature_numerator") * 4 / num(song, "signature_denominator");
    status = notes.length ? "" : "No Arrangement View MIDI notes found";
    var mineClips = [];
    try {
        var cl = ids(new LiveAPI("this_device canonical_parent").get("arrangement_clips"));
        for (i = 0; i < cl.length; i++) mineClips = mineClips.concat(clipNotes(cl[i]));
    } catch (e) {}
    if (mineClips.length > 100) status = "Move this device to its own empty MIDI track";
}

function tick() {
    var w = this.patcher.wind;
    if (!w.visible) return;
    var W = w.size[0], H = w.size[1], r = this.box.rect;
    if (r[2] - r[0] !== W || r[3] - r[1] !== H) this.box.rect = [0, 0, W, H];
    looping = num(song, "loop");
    if (playing) armed = null;
    now = stepMode ? cursor : armed !== null ? armed : num(song, "current_song_time");
    playing = num(song, "is_playing");
    if (stepMode && playing) stepMode = 0;
    runTimed();
    judge();
    mgraphics.redraw();
}

function isMine(h) { return mine === 3 || (mine === 1 && h === 0) || (mine === 2 && h === 1); }

function restoreMutes() {
    for (var i in savedMute) new LiveAPI("live_set tracks " + i).set("mute", savedMute[i]);
    savedMute = {};
}

function applyMutes() {
    restoreMutes();
    for (var h = 0; h < hands.length; h++) {
        var hidden = (view === 1 && h !== 0) || (view === 2 && h !== 1);
        if (!hidden && !(muteMine && isMine(h))) continue;
        if (hands[h] < 0 || split) continue;
        var tr = new LiveAPI("live_set tracks " + hands[h]);
        savedMute[hands[h]] = num(tr, "mute");
        tr.set("mute", 1);
    }
}

function resetFrom(t) {
    for (var i = 0; i < notes.length; i++) if (notes[i].s >= t - WINDOW) notes[i].st = 0;
    judgeFrom = t - 0.05;
}

function setView(v) {
    view = v;
    applyMutes();
}

function setMine(m) {
    mine = m;
    // never leave a hand you are playing hidden
    if ((view === 1 && (m === 2 || m === 3)) || (view === 2 && (m === 1 || m === 3))) view = 0;
    if (!m) stepMode = 0;
    score = {hit: 0, wrong: 0, miss: 0};
    resetFrom(now);
    applyMutes();
}

// step mode: the notes of yours that start at the next point at or after t
function group(t) {
    var i, g = [];
    for (i = 0; i < notes.length; i++) {
        var n = notes[i];
        if (!isMine(n.h) || n.s < t - 0.02) continue;
        if (g.length && n.s > g[0].s + 0.02) break;
        g.push(n);
    }
    return g;
}

function stepTo(t) {
    if (looping) {
        var a = num(song, "loop_start"), b = a + num(song, "loop_length");
        var next = group(t);
        if (t < a || !next.length || next[0].s >= b - 0.02) t = a;
    }
    var g = group(t);
    if (!g.length) return;
    cursor = g[0].s;
    stepId++;
    now = cursor;
    for (var i = 0; i < g.length; i++) g[i].st = 0;
}

function toggleStep() {
    stepMode = !stepMode;
    if (!stepMode) { jump(now); return; }
    if (!mine) setMine(3);
    song.call("stop_playing");
    playing = 0;
    stepTo(now);
}

// a key from your MIDI keyboard
function played(pitch, vel) {
    if (!song) return;
    var p = pitch + 12 * octave, i, n;
    if (test) {                               // no lights or hints during a test
        if (test.on && vel) {
            if (!test.timed) test.got.push(p);
            else if (test.running) test.got.push({p: p, t: num(song, "current_song_time")});
            mgraphics.redraw();
        }
        return;
    }
    if (!vel) {
        delete held[p];
        if (mine && stepMode) checkStep();
        mgraphics.redraw();
        return;
    }
    var h = held[p] = {good: -1};
    if (mine && stepMode) {
        h.good = 0;
        h.step = stepId;
        var g = group(cursor);
        for (i = 0; i < g.length; i++) if (g[i].p === p) h.good = 1;
        if (!h.good) score.wrong++;
        checkStep();
    } else if (mine && num(song, "is_playing")) {
        var t = num(song, "current_song_time"), best = null;
        for (i = 0; i < notes.length; i++) {
            n = notes[i];
            if (n.p !== p || n.st === 1 || !isMine(n.h) || Math.abs(n.s - t) > WINDOW) continue;
            if (!best || Math.abs(n.s - t) < Math.abs(best.s - t)) best = n;
        }
        if (best) { if (best.st === 2) score.miss--; best.st = 1; score.hit++; h.good = 1; }
        else { score.wrong++; h.good = 0; }
    }
    mgraphics.redraw();
}

// Wait for me moves on only when every note is held down together,
// each pressed for this step, with no wrong key still down
function checkStep() {
    var g = group(cursor), i, q, ready_ = g.length > 0;
    for (i = 0; i < g.length; i++) {
        var k = held[g[i].p];
        g[i].st = k && k.step === stepId ? 1 : 0;
        if (!g[i].st) ready_ = false;
    }
    for (q in held) if (held[q].step === stepId && !held[q].good) ready_ = false;
    if (!ready_) return;
    score.hit += g.length;
    stepTo(cursor + 0.03);
}

function judge() {
    if (now < lastNow - 0.05 || now > lastNow + 2) resetFrom(now);
    lastNow = now;
    if (!mine || !playing || stepMode) return;
    for (var i = 0; i < notes.length; i++) {
        var n = notes[i];
        if (n.s > now - WINDOW) break;
        if (!n.st && n.s >= judgeFrom && isMine(n.h)) { n.st = 2; score.miss++; }
    }
}

function stepBar(dir) {
    var b = dir < 0 ? Math.ceil(now / beatsPerBar - 0.001) - 1 : Math.floor(now / beatsPerBar + 0.001) + 1;
    jump(Math.max(0, b * beatsPerBar));
}

// move to the previous or next note or chord of the hand you are working on
function stepNote(dir) {
    var i, t = null;
    for (i = 0; i < notes.length; i++) {
        var n = notes[i];
        if (mine ? !isMine(n.h) : (view === 1 && n.h !== 0) || (view === 2 && n.h !== 1)) continue;
        if (dir > 0 && n.s > now + 0.02) { t = n.s; break; }
        if (dir < 0) { if (n.s >= now - 0.02) break; t = n.s; }
    }
    if (t === null) return;
    if (num(song, "is_playing")) song.call("stop_playing");
    jump(t);
}

function togglePlay() {
    stepMode = 0;
    if (num(song, "is_playing")) { song.call("stop_playing"); return; }
    var start = armed;
    song.call("continue_playing");
    // continue_playing resumes where Live last stopped, so move to the spot you picked
    if (start !== null) { song.set("current_song_time", start); now = lastNow = start; resetFrom(start); }
    armed = null;
}

// computer keyboard, while this window is in front
function keypress(k) {
    if (!song || !this.patcher.wind.visible) return;
    if (test) {
        if (k === 32 && test.on) { finishTest(); mgraphics.redraw(); }
        return;
    }
    if (k === 28) stepNote(-1);
    else if (k === 29) stepNote(1);
    else if (k === 32) togglePlay();
    else return;
    mgraphics.redraw();
}

// position of a pitch measured in white keys
function whitePos(p) {
    var w = [0, 0.5, 1, 1.5, 2, 3, 3.5, 4, 4.5, 5, 5.5, 6];
    return Math.floor(p / 12) * 7 + w[p % 12];
}

// comfortable and largest reach, in white keys, for each pair of fingers
var REACH = {"12": [2, 5], "13": [3.5, 6], "14": [5, 7], "15": [6.5, 8], "23": [1.2, 3],
             "24": [2.3, 4], "25": [3.8, 6], "34": [1.1, 2.5], "35": [2.3, 4], "45": [1.1, 3]};

// cost of having finger f on position x and finger g on position y (right-hand view)
function pairCost(f, x, g, y) {
    if (f === g) return x === y ? 0 : 2 + Math.abs(y - x) * 0.8;
    if (f > g) return pairCost(g, y, f, x);
    var d = y - x, r = REACH["" + f + g];
    var c = (d - r[0]) * (d - r[0]) * 0.15;
    if (d > r[1]) c += (d - r[1]) * 3;
    if (d < 0) c += (f === 1 && d > -3) ? 1 : 3 - d * 2;     // crossing over; thumb-under is cheap
    return c;
}

function combos(k) {
    var out = [];
    (function go(start, acc) {
        if (acc.length === k) { out.push(acc); return; }
        for (var f = start; f <= 5; f++) go(f + 1, acc.concat(f));
    })(1, []);
    return out;
}

// pick fingers for one hand with dynamic programming over its notes and chords
function fingerHand(h) {
    var list = [], i, j, a, b, x, y;
    for (i = 0; i < notes.length; i++) {
        var n = notes[i];
        if (n.h !== h) continue;
        var g = list[list.length - 1];
        if (!g || n.s - g.s > 0.05) list.push(g = {s: n.s, end: 0, notes: []});
        g.notes.push(n);
        g.end = Math.max(g.end, n.s + n.d);
    }
    groups[h] = list;
    var dir = h === 0 ? 1 : -1, prev = null;      // the left hand is a mirror image
    for (i = 0; i < list.length; i++) {
        var gr = list[i];
        gr.notes.sort(function (p, q) { return dir * (p.p - q.p); });
        var use = gr.notes.slice(0, 5);
        var opts = combos(use.length).map(function (set) {
            var own = 0, m, q;
            for (m = 0; m < use.length; m++) {
                if ((set[m] === 1 || set[m] === 5) && BLACK[use[m].p % 12]) own += 0.6;
                if (set[m] === 4) own += 0.4;
                for (q = m + 1; q < use.length; q++)
                    own += pairCost(set[m], dir * whitePos(use[m].p), set[q], dir * whitePos(use[q].p));
            }
            return {set: set, use: use, own: own, cost: 1e9, back: null};
        });
        for (a = 0; a < opts.length; a++) {
            var o = opts[a];
            if (!prev) { o.cost = o.own; continue; }
            for (b = 0; b < prev.length; b++) {
                var p = prev[b], t = 0;
                for (x = 0; x < p.set.length; x++)
                    for (y = 0; y < o.set.length; y++)
                        t += pairCost(p.set[x], dir * whitePos(p.use[x].p), o.set[y], dir * whitePos(o.use[y].p));
                var total = p.cost + o.own + t / (p.set.length * o.set.length);
                if (total < o.cost) { o.cost = total; o.back = p; }
            }
        }
        gr.opts = opts;
        prev = opts;
    }
    if (!prev) return;
    var best = prev[0];
    for (a = 1; a < prev.length; a++) if (prev[a].cost < best.cost) best = prev[a];
    for (i = list.length - 1; i >= 0; i--) {
        for (j = 0; j < best.use.length; j++) best.use[j].f = best.set[j];
        delete list[i].opts;
        best = best.back;
    }
}

function line_(x1, y1, x2, y2, width, c, alpha) {
    mgraphics.set_source_rgba(c[0], c[1], c[2], alpha);
    mgraphics.set_line_width(width);
    mgraphics.move_to(x1, y1);
    mgraphics.line_to(x2, y2);
    mgraphics.stroke();
}

function dot(x, y, r, c, alpha) {
    mgraphics.set_source_rgba(c[0], c[1], c[2], alpha);
    mgraphics.arc(x, y, r, 0, Math.PI * 2);
    mgraphics.fill();
}

// the chord being played now, or else the next one coming
function handGroup(h) {
    var list = groups[h], i, last = null;
    for (i = 0; i < list.length; i++) {
        if (list[i].s > now + 0.02) return last && now < last.end ? last : list[i];
        last = list[i];
    }
    return last;
}

function drawHand(h, keys, ww, kbY, kbH, H, color) {
    var g = handGroup(h);
    if (!g) return;
    var dir = h === 0 ? 1 : -1, tips = [], known = [], f, i;
    for (i = 0; i < g.notes.length; i++) {
        var n = g.notes[i], k = keys[n.p];
        if (!n.f || !k) continue;
        tips[n.f] = {x: k.x + k.w / 2, y: kbY + kbH * (k.b ? 0.45 : 0.78), on: n.s <= now + 0.001 && n.s + n.d > now};
        known.push(n.f);
    }
    if (!known.length) return;
    known.sort();
    for (f = 1; f <= 5; f++) {            // place resting fingers around the ones in use
        if (tips[f]) continue;
        var below = 0, above = 0;
        for (i = 0; i < known.length; i++) {
            if (known[i] < f) below = known[i];
            else if (!above) above = known[i];
        }
        var x = below && above ? tips[below].x + (tips[above].x - tips[below].x) * (f - below) / (above - below)
              : below ? tips[below].x + dir * ww * (f - below)
              : tips[above].x - dir * ww * (above - f);
        tips[f] = {x: x, y: kbY + kbH * 0.9, idle: 1};
    }
    var cx = (tips[2].x + tips[3].x + tips[4].x) / 3;
    var py = Math.min(H - 16, kbY + kbH + 28), skin = h === 0 ? [0.55, 0.72, 0.9] : [0.92, 0.62, 0.8];
    var wide = Math.max(ww * 2.6, Math.abs(tips[5].x - tips[2].x) * 0.8);
    var thick = Math.max(6, Math.min(16, ww * 0.55));
    for (f = 1; f <= 5; f++) {
        var bx = f === 1 ? cx - dir * wide * 0.55 : cx + (f - 3.5) * dir * wide / 3.2;
        line_(bx, f === 1 ? py + 8 : py, tips[f].x, tips[f].y, f === 1 ? thick * 1.2 : thick, skin, 0.8);
    }
    line_(cx - wide / 2, py + 8, cx + wide / 2, py + 8, 26, skin, 0.85);
    for (f = 1; f <= 5; f++) {
        var t = tips[f], r = thick * 0.75;
        dot(t.x, t.y, r, t.idle ? skin : color, t.idle ? 0.85 : 1);
        if (!t.idle) text(String(f), t.x - 3, t.y + 4, 11, [0.05, 0.05, 0.08]);
    }
}

// ---- track menus
function trackName(h) {
    if (hands[h] < 0 || hands[h] === undefined) return "None";
    for (var i = 0; i < midiTracks.length; i++)
        if (midiTracks[i].index === hands[h]) return (midiTracks[i].index + 1) + " " + midiTracks[i].name.slice(0, 18);
    return "?";
}

function choose(h, value) {
    pick[h] = value;
    menu = -1;
    scan();
    if (stepMode) stepTo(now);
}

function drawMenu(x, y) {
    var items = [["Auto", -1], ["None", -2]], i;
    for (i = 0; i < midiTracks.length; i++)
        items.push([(midiTracks[i].index + 1) + " " + midiTracks[i].name.slice(0, 24) + " (" + midiTracks[i].notes.length + " notes)", midiTracks[i].index]);
    var h = menu;
    buttons = [];                        // the menu takes all clicks while open
    box_(x, y, 280, items.length * 26 + 6, [0.14, 0.14, 0.17]);
    for (i = 0; i < items.length; i++)
        button(items[i][0], x + 4, y + 4 + i * 26, pick[h] === items[i][1], (function (v) {
            return function () { choose(h, v); };
        })(items[i][1]));
    buttons.push({x: 0, y: 0, w: 1e5, h: 1e5, f: function () { menu = -1; }});
}

// guess which hand plays each note of a single piano part (beam search over chords)
function autoSplit(list) {
    var order = list.slice(0).sort(function (a, b) { return a.s - b.s || a.p - b.p; });
    var groups_ = [], i, j;
    for (i = 0; i < order.length; i++) {
        var g = groups_[groups_.length - 1];
        if (!g || order[i].s - g.s > 0.05) groups_.push(g = {s: order[i].s, n: []});
        g.n.push(order[i]);
    }
    // each hand remembers where it is, its recent reach, and when it last played
    var beam = [{cost: 0, L: {pos: 46, t: -99, lo: 46, hi: 46, end: 0}, R: {pos: 70, t: -99, lo: 70, hi: 70, end: 0}, k: 0, back: null}];
    function play(hand, ns, s, home) {
        if (!ns.length) return {h: hand, c: 0};
        var lo = ns[0].p, hi = ns[ns.length - 1].p, mid = (lo + hi) / 2, c = 0, end = 0, m;
        for (m = 0; m < ns.length; m++) end = Math.max(end, ns[m].s + ns[m].d);
        var gap = Math.max(0.25, s - hand.t);
        if (hi - lo > 12) c += (hi - lo - 12) * 3;
        if (ns.length > 5) c += (ns.length - 5) * 20;
        var jumpBy = Math.max(0, Math.abs(mid - hand.pos) - 4);
        c += jumpBy * 0.25 / Math.sqrt(gap);
        // notes played in quick succession still have to sit under one hand
        if (s - hand.t < 1) {
            var reach = Math.max(hi, hand.hi) - Math.min(lo, hand.lo);
            if (reach > 12) c += (reach - 12) * 0.4;
        }
        c += Math.abs(mid - home) * 0.04;
        var fresh = s - hand.t >= 1;
        return {c: c, h: {pos: mid, t: s, end: end,
            lo: fresh ? lo : Math.min(lo, hand.lo + (mid - hand.pos) * 0.5),
            hi: fresh ? hi : Math.max(hi, hand.hi + (mid - hand.pos) * 0.5)}};
    }
    for (i = 0; i < groups_.length; i++) {
        var gr = groups_[i], next = [];
        gr.n.sort(function (a, b) { return a.p - b.p; });
        for (j = 0; j < beam.length; j++) {
            var st = beam[j];
            for (var k = 0; k <= gr.n.length; k++) {     // lowest k notes go to the left hand
                var l = play(st.L, gr.n.slice(0, k), gr.s, 48), r = play(st.R, gr.n.slice(k), gr.s, 72);
                var cross = Math.max(0, l.h.pos - r.h.pos + 3) * 0.6;
                next.push({cost: st.cost + l.c + r.c + cross, L: l.h, R: r.h, k: k, back: st});
            }
        }
        next.sort(function (a, b) { return a.cost - b.cost; });
        beam = next.slice(0, 120);
    }
    var best = beam[0];
    for (i = groups_.length - 1; i >= 0; i--) {
        for (j = 0; j < groups_[i].n.length; j++) groups_[i].n[j].auto = j < best.k ? 1 : 0;
        best = best.back;
    }
}

function switchHand(n) {
    var key = hands[0] + "|" + n.s + "|" + n.p;
    if (swapped[key]) delete swapped[key]; else swapped[key] = 1;
    n.h = 1 - n.h;
    fingerHand(0);
    fingerHand(1);
}

// ---- memory test: play with nothing on screen, get graded afterwards
function startTest() {
    if (!notes.length) return;
    if (!mine) setMine(3);
    if (num(song, "is_playing")) song.call("stop_playing");
    stepMode = 0; held = {}; menu = -1;
    var a = 0, b = 1e9;
    if (num(song, "loop")) { a = num(song, "loop_start"); b = a + num(song, "loop_length"); }
    var want = notes.filter(function (n) { return isMine(n.h) && n.s >= a - 0.02 && n.s < b - 0.02; });
    want.sort(function (x, y) { return x.s - y.s || x.p - y.p; });
    test = {on: 1, want: want, got: [], result: null, part: b < 1e9 ? "the looped section" : "the whole song"};
}

// match what you played against what is written, in order (timing is not graded)
function grade(want, got) {
    var n = want.length, m = got.length, i, j, t = [];
    for (i = 0; i <= n; i++) { t.push([]); for (j = 0; j <= m; j++) t[i].push(0); }
    for (i = n - 1; i >= 0; i--)
        for (j = m - 1; j >= 0; j--)
            t[i][j] = want[i].p === got[j] ? t[i + 1][j + 1] + 1 : Math.max(t[i + 1][j], t[i][j + 1]);
    var at = [], used = [];
    for (i = 0, j = 0; i < n && j < m;) {
        if (want[i].p === got[j] && t[i][j] === t[i + 1][j + 1] + 1) { at[i] = j; used[j] = 1; i++; j++; }
        else if (t[i + 1][j] >= t[i][j + 1]) i++;
        else j++;
    }
    // notes struck together can arrive in any order, so look nearby for the rest
    for (i = 0; i < n; i++) {
        if (at[i] !== undefined) continue;
        var from = 0, to = m - 1, k;
        for (k = i - 1; k >= 0; k--) if (at[k] !== undefined && want[k].s < want[i].s - 0.05) { from = at[k] + 1; break; }
        for (k = i + 1; k < n; k++) if (at[k] !== undefined && want[k].s > want[i].s + 0.05) { to = at[k] - 1; break; }
        for (j = from; j <= to; j++) if (!used[j] && got[j] === want[i].p) { at[i] = j; used[j] = 1; break; }
    }
    var last = -1, correct = 0, bad = {};
    for (i = 0; i < n; i++) if (at[i] !== undefined) { last = i; correct++; }
    var reached = last < 0 ? 0 : want[last].s;
    var attempted = 0, missed = 0;
    for (i = 0; i < n; i++) {
        if (want[i].s > reached + 0.05 || last < 0) continue;
        attempted++;
        if (at[i] === undefined) { missed++; bad[barOf(want[i].s)] = 1; }
    }
    // extra keys count against the bar you were in when you pressed them
    var extra = 0, bar = n ? barOf(want[0].s) : 1, owner = [];
    for (i = 0; i < n; i++) if (at[i] !== undefined) owner[at[i]] = barOf(want[i].s);
    for (j = 0; j < m; j++) {
        if (used[j]) bar = owner[j];
        else { extra++; bad[bar] = 1; }
    }
    var bars = Object.keys(bad).map(Number).sort(function (x, y) { return x - y; });
    return {total: n, correct: correct, attempted: attempted, missed: missed, extra: extra,
            reached: last < 0 ? 0 : barOf(reached), end: n ? barOf(want[n - 1].s) : 0, bars: bars};
}

function barOf(t) { return Math.floor(t / beatsPerBar + 0.001) + 1; }

function finishTest() {
    if (test.timed) {
        var stopped = test.running ? num(song, "current_song_time") - 400 / test.msPerBeat : -1;
        if (stopped >= test.to - 1.5) stopped = test.to;
        test.result = gradeTimed(test.want, test.got, test.msPerBeat, stopped);
        endTimed();
    } else test.result = grade(test.want, test.got);
    test.on = 0;
}

// ---- timed memory test: the song runs, your part is silent, a metronome keeps time
function startTimed() {
    startTest();
    if (!test) return;
    var bpm = num(song, "tempo");
    var a = 0, b = 0, i, want = test.want;
    if (!want.length) return;
    if (num(song, "loop")) { a = num(song, "loop_start"); b = a + num(song, "loop_length"); }
    else {
        a = Math.floor(want[0].s / beatsPerBar) * beatsPerBar;
        for (i = 0; i < want.length; i++) b = Math.max(b, want[i].s + want[i].d);
    }
    test.timed = 1; test.from = a; test.to = b + 0.5; test.msPerBeat = 60000 / bpm;
    test.countEnd = Date.now() + 4 * test.msPerBeat;
    test.running = 0; test.seen = 0;
    test.restore = {view: view, mute: muteMine, click: num(song, "metronome"), loop: num(song, "loop")};
    view = 0; muteMine = 1; applyMutes();
    song.set("loop", 0);
    song.set("metronome", 1);
}

function endTimed() {
    if (!test || !test.restore) return;
    var r = test.restore;
    test.restore = null;
    if (test.running) song.call("stop_playing");
    song.set("metronome", r.click);
    song.set("loop", r.loop);
    view = r.view; muteMine = r.mute;
    applyMutes();
    resetFrom(test.from);
    armed = test.from;
    song.set("current_song_time", test.from);
}

function runTimed() {
    if (!test || !test.on || !test.timed) return;
    if (!test.running) {
        if (Date.now() < test.countEnd) return;
        test.running = 1;
        armed = null;
        song.call("continue_playing");
        song.set("current_song_time", test.from);
        return;
    }
    var t = num(song, "current_song_time");
    if (t >= test.from && t < test.to) test.seen = 1;
    if (test.seen && (t >= test.to || !num(song, "is_playing"))) finishTest();
}

// match each key to the nearest written note of that pitch, and measure how far off it was
function gradeTimed(want, got, ms, stopped) {
    var used = [], i, j, late = [], bad = {}, correct = 0, onTime = 0, early = 0, behind = 0, wrong = 0, missed = 0, total = 0;
    for (j = 0; j < got.length; j++) {
        var best = -1, gap = 400 / ms;                 // within 0.4 s counts as that note
        for (i = 0; i < want.length; i++) {
            var d = Math.abs(want[i].s - got[j].t);
            if (!used[i] && want[i].p === got[j].p && d <= gap) { best = i; gap = d; }
        }
        if (best < 0) { wrong++; bad[barOf(got[j].t)] = 1; continue; }
        used[best] = 1; correct++;
        var off = (got[j].t - want[best].s) * ms;
        late.push(off);
        if (Math.abs(off) <= 120) onTime++;
        else { if (off < 0) early++; else behind++; bad[barOf(want[best].s)] = 1; }
    }
    for (i = 0; i < want.length; i++) {
        if (want[i].s > stopped) continue;
        total++;
        if (!used[i]) { missed++; bad[barOf(want[i].s)] = 1; }
    }
    late.sort(function (x, y) { return x - y; });
    return {timed: 1, total: total, correct: correct, onTime: onTime, early: early, late: behind, wrong: wrong, missed: missed,
            typical: late.length ? Math.round(late[Math.floor(late.length / 2)]) : 0,
            bars: Object.keys(bad).map(Number).sort(function (x, y) { return x - y; })};
}

function drawTest(W, H) {
    var x = 40, y = 70, gold = [1, 0.85, 0.4], white = [0.95, 0.95, 0.95];
    var who = mine === 1 ? "right hand" : mine === 2 ? "left hand" : "both hands";
    if (test.on) {
        if (test.timed) {
            var left = Math.ceil((test.countEnd - Date.now()) / test.msPerBeat);
            text("Timed test: " + who + ", " + test.part, x, y, 24, white);
            text("Play in time with the metronome. Your part is silent.", x, y + 40, 15, white);
            text(test.running ? "Keys pressed: " + test.got.length : "Starting in " + Math.max(1, left), x, y + 80, test.running ? 15 : 36, gold);
            var tb = button("Finish and grade", x, y + 100, true, finishTest);
            button("Cancel", tb, y + 100, false, function () { endTimed(); test = null; });
            return;
        }
        text("Memory test: " + who + ", " + test.part, x, y, 24, white);
        text("Play from memory at your own pace. Nothing is shown until you finish.", x, y + 40, 15, white);
        text("Keys pressed: " + test.got.length, x, y + 75, 15, gold);
        var bx = button("Finish and grade", x, y + 100, true, finishTest);
        button("Cancel", bx, y + 100, false, function () { test = null; });
        return;
    }
    var r = test.result;
    if (r.timed) {
        var notesPct = r.total + r.wrong ? Math.round(100 * r.correct / (r.total + r.wrong)) : 0;
        var timePct = r.correct ? Math.round(100 * r.onTime / r.correct) : 0;
        text("Timed result: " + who + ", " + test.part, x, y, 24, white);
        text("Notes " + notesPct + "%    Timing " + timePct + "%", x, y + 70, 40, gold);
        text("Correct: " + r.correct + " of " + r.total + "     Missed: " + r.missed + "     Wrong: " + r.wrong, x, y + 110, 16, white);
        text("On time: " + r.onTime + "     Early: " + r.early + "     Late: " + r.late, x, y + 138, 16, white);
        text(r.correct ? "Typically " + Math.abs(r.typical) + " ms " + (r.typical < 0 ? "early" : "late") : "No notes matched.", x, y + 166, 16, white);
        var tl = r.bars.slice(0, 20).join(", ") + (r.bars.length > 20 ? " and more" : "");
        text(r.bars.length ? "Practice these bars: " + tl : "Clean run.", x, y + 194, 16, gold);
        var tb2 = button("Try again", x, y + 220, true, startTimed);
        button("Back to practice", tb2, y + 220, false, function () { test = null; });
        return;
    }
    var pct = r.correct + r.extra ? Math.round(100 * r.correct / (r.attempted + r.extra)) : 0;
    text("Result: " + who + ", " + test.part, x, y, 24, white);
    text(pct + "%", x, y + 70, 48, gold);
    text("Correct notes: " + r.correct + " of " + r.attempted + " up to where you stopped", x, y + 110, 16, white);
    text("Missed: " + r.missed + "     Extra or wrong keys: " + r.extra, x, y + 138, 16, white);
    text("You got to bar " + r.reached + " of " + r.end + "  (" + r.correct + " of " + r.total + " notes in all)", x, y + 166, 16, white);
    var list = r.bars.slice(0, 20).join(", ") + (r.bars.length > 20 ? " and more" : "");
    text(r.bars.length ? "Practice these bars: " + list : r.correct ? "No mistakes in what you played." : "No matching notes yet.", x, y + 194, 16, gold);
    var bx2 = button("Try again", x, y + 220, true, startTest);
    button("Back to practice", bx2, y + 220, false, function () { test = null; });
}

function sectionAt(t) {
    var i, s = -1;
    for (i = 0; i < cues.length; i++) if (cues[i].t <= t + 0.01) s = i;
    return s;
}

function sectionEnd(i) {
    if (i + 1 < cues.length) return cues[i + 1].t;
    var end = cues[i].t, k;
    for (k = 0; k < notes.length; k++) end = Math.max(end, notes[k].s + notes[k].d);
    return Math.ceil(end / beatsPerBar) * beatsPerBar;
}

function jump(t) {
    if (stepMode) { stepTo(t); return; }
    song.set("current_song_time", t);
    armed = num(song, "is_playing") ? null : t;
    now = lastNow = t;
    resetFrom(t);
}

function loopRange(start, length) {
    song.set("loop_start", start);
    song.set("loop_length", length);
    song.set("loop", 1);
    looping = 1;
    jump(start);
}

function box_(x, y, w, h, c) {
    mgraphics.set_source_rgba(c[0], c[1], c[2], c.length > 3 ? c[3] : 1);
    mgraphics.rectangle(x, y, w, h);
    mgraphics.fill();
}

function text(s, x, y, size, c) {
    mgraphics.set_source_rgba(c[0], c[1], c[2], 1);
    mgraphics.select_font_face("Arial");
    mgraphics.set_font_size(size);
    mgraphics.move_to(x, y);
    mgraphics.show_text(s);
}

function button(label, x, y, on, action) {
    var w = label.length * 7 + 18;
    box_(x, y, w, 24, on ? [0.32, 0.55, 0.95] : [0.22, 0.22, 0.25]);
    text(label, x + 9, y + 16, 12, [1, 1, 1]);
    buttons.push({x: x, y: y, w: w, h: 24, f: action});
    return x + w + 6;
}

function paint() {
    var size = mgraphics.size, W = size[0], H = size[1];
    var i, p, n;
    buttons = [];
    noteBoxes = [];
    box_(0, 0, W, H, [0.08, 0.08, 0.1]);
    if (test) { drawTest(W, H); return; }

    // key layout
    var whites = 0;
    for (p = lo; p <= hi; p++) if (!BLACK[p % 12]) whites++;
    var ww = W / whites, keys = {}, x = 0;
    for (p = lo; p <= hi; p++) {
        if (BLACK[p % 12]) keys[p] = {x: x - ww * 0.3, w: ww * 0.6, b: 1};
        else { keys[p] = {x: x, w: ww, b: 0}; x += ww; }
    }
    var kbH = Math.max(60, Math.min(130, H * 0.18)), handH = showHands ? 56 : 0, kbY = H - kbH - handH;

    // controls
    var bx = 8;
    bx = button(playing ? "Stop" : "Play", bx, 8, playing, function () {
        togglePlay(); });
    bx = button("Both", bx + 8, 8, view === 0, function () { setView(0); });
    bx = button("Left", bx, 8, view === 2, function () { setView(2); });
    bx = button("Right", bx, 8, view === 1, function () { setView(1); });
    var cur = sectionAt(now);
    bx = button("Loop section", bx + 8, 8, false, function () {
        if (cur >= 0) loopRange(cues[cur].t, sectionEnd(cur) - cues[cur].t); });
    bx = button("Loop 2 bars", bx, 8, false, function () {
        loopRange(Math.floor(now / beatsPerBar + 0.001) * beatsPerBar, beatsPerBar * 2); });
    bx = button("Loop off", bx, 8, !looping, function () { song.set("loop", 0); looping = 0; });
    bx = button("<", bx + 8, 8, false, function () { stepBar(-1); });
    bx = button(">", bx, 8, false, function () { stepBar(1); });
    bx = button("Zoom +", bx + 8, 8, false, function () { lookahead = Math.max(2, lookahead / 1.5); });
    bx = button("Zoom -", bx, 8, false, function () { lookahead = Math.min(32, lookahead * 1.5); });
    bx = button("Rescan", bx, 8, false, function () { scan(); });

    text("I play:", 8, 54, 12, [0.8, 0.8, 0.85]);
    var px = 58;
    px = button("Off", px, 38, mine === 0, function () { setMine(0); });
    px = button("Left", px, 38, mine === 2, function () { setMine(2); });
    px = button("Right", px, 38, mine === 1, function () { setMine(1); });
    px = button("Both", px, 38, mine === 3, function () { setMine(3); });
    px = button("Mute my part", px + 8, 38, muteMine, function () { muteMine = !muteMine; applyMutes(); });
    px = button("Wait for me", px, 38, stepMode, toggleStep);
    px = button("Oct -", px + 8, 38, false, function () { octave--; held = {}; });
    px = button("Oct +", px, 38, false, function () { octave++; held = {}; });
    px = button("Memory test", px, 38, false, startTest);
    px = button("Timed test", px, 38, false, startTimed);
    px = button("Reset score", px, 38, false, function () { score = {hit: 0, wrong: 0, miss: 0}; resetFrom(now); });
    var tries = score.hit + score.wrong + score.miss;
    text("Hit " + score.hit + "   Wrong " + score.wrong + "   Missed " + score.miss +
         (tries ? "   " + Math.round(100 * score.hit / tries) + "%" : "") +
         (octave ? "   Keyboard " + (octave > 0 ? "+" : "") + octave + " oct" : ""), px + 6, 54, 12, [1, 0.85, 0.4]);

    var tx = button("Right track: " + trackName(0), 8, 68, menu === 0, function () { menu = menu === 0 ? -1 : 0; });
    tx = button("Left track: " + trackName(1), tx, 68, menu === 1, function () { menu = menu === 1 ? -1 : 1; });
    tx = button("Show hands", tx + 8, 68, showHands, function () { showHands = !showHands; });
    tx = button("Finger numbers", tx, 68, showFingers, function () { showFingers = !showFingers; });
    if (split) text("One track: hands are guessed, click a note to switch", tx + 6, 84, 12, [1, 0.85, 0.4]);

    // section strip, wrapping as needed
    var sx = 8, sy = 98;
    for (i = 0; i < cues.length; i++) {
        var bw = cues[i].name.length * 7 + 24;
        if (sx + bw > W) { sx = 8; sy += 28; }
        sx = button(cues[i].name, sx, sy, i === cur, (function (t) {
            return function () { if (looping) song.set("loop", 0); looping = 0; jump(t); };
        })(cues[i].t));
    }
    var top = sy + 34;
    var fallH = kbY - top, ppb = fallH / lookahead;

    // lane and bar lines
    for (p = lo; p <= hi; p++)
        if (p % 12 === 0) box_(keys[p].x, top, 1, fallH, [0.25, 0.25, 0.3]);
    for (var b = Math.ceil(now / beatsPerBar) * beatsPerBar; b < now + lookahead; b += beatsPerBar) {
        var ly = kbY - (b - now) * ppb;
        box_(0, ly, W, 1, [0.3, 0.3, 0.36]);
        text(String(Math.round(b / beatsPerBar) + 1), 4, ly - 3, 11, [0.6, 0.6, 0.68]);
    }

    // falling notes: white-key notes first so black-key notes sit on top
    var color = [[0.36, 0.72, 1.0], [1.0, 0.55, 0.85]], lit = {};
    for (var pass = 0; pass < 2; pass++) {
        for (i = 0; i < notes.length; i++) {
            n = notes[i];
            if (n.s > now + lookahead) break;
            var k = keys[n.p];
            if (k.b !== pass || n.s + n.d <= now) continue;
            if ((view === 1 && n.h !== 0) || (view === 2 && n.h !== 1)) continue;
            var y1 = Math.min(kbY, kbY - (n.s - now) * ppb);
            var y0 = Math.max(top, kbY - (n.s + n.d - now) * ppb);
            var c = n.st === 1 ? [0.3, 0.9, 0.45] : n.st === 2 ? [0.95, 0.3, 0.3] : color[n.h];
            box_(k.x + 1, y0, k.w - 2, Math.max(2, y1 - y0 - 2), k.b ? [c[0] * 0.7, c[1] * 0.7, c[2] * 0.7] : c);
            noteBoxes.push({x: k.x, y: y0 - 2, w: k.w, h: y1 - y0 + 2, n: n});
            if (y1 - y0 >= 9 && k.w > 9) {
                var finger = showFingers && n.f ? String(n.f) : "";
                var label = !finger ? NAMES[n.p % 12] : k.w > 26 ? NAMES[n.p % 12] + " " + finger : finger;
                text(label, k.x + 3, y1 - (y1 - y0 > 14 ? 5 : 2), Math.max(9, Math.min(12, k.w * 0.55, y1 - y0)), [0.05, 0.05, 0.08]);
            }
            if (n.s <= now + 0.001) lit[n.p] = c;
        }
    }

    // your keys: green when right, red when wrong, white-yellow when not being judged
    for (var q in held) lit[q] = held[q].good === 1 ? [0.2, 0.85, 0.35] : held[q].good === 0 ? [0.95, 0.2, 0.2] : [1, 0.85, 0.3];

    // keyboard
    for (pass = 0; pass < 2; pass++) {
        for (p = lo; p <= hi; p++) {
            var key = keys[p];
            if (key.b !== pass) continue;
            box_(key.x + 0.5, kbY, key.w - 1, key.b ? kbH * 0.62 : kbH,
                 lit[p] ? lit[p] : (key.b ? [0.05, 0.05, 0.06] : [0.94, 0.94, 0.92]));
            if (p % 12 === 0) text("C" + (Math.floor(p / 12) - 2), key.x + 2, kbY + kbH - 6, 10, [0.3, 0.3, 0.3]);
        }
    }
    box_(0, kbY - 2, W, 2, [1, 0.8, 0.3]);
    if (showHands)
        for (var hh = 0; hh < 2; hh++)
            if (!(view === 1 && hh !== 0) && !(view === 2 && hh !== 1))
                drawHand(hh, keys, ww, kbY, kbH, H, color[hh]);
    if (status) text(status, 20, top + 30, 16, [1, 0.8, 0.3]);
    if (menu >= 0) drawMenu(menu === 0 ? 8 : 200, 96);
}

function onclick(x, y) {
    for (var i = 0; i < buttons.length; i++) {
        var b = buttons[i];
        if (x >= b.x && x <= b.x + b.w && y >= b.y && y <= b.y + b.h) {
            b.f();
            mgraphics.redraw();
            return;
        }
    }
    // click a falling note to move it to the other hand; last drawn is on top
    for (var j = noteBoxes.length - 1; split && j >= 0; j--) {
        var r = noteBoxes[j];
        if (x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h) {
            switchHand(r.n);
            mgraphics.redraw();
            return;
        }
    }
}

function onresize() { mgraphics.redraw(); }
function notifydeleted() { if (task) task.cancel(); try { endTimed(); restoreMutes(); } catch (e) {} }
