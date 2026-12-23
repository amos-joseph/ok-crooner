#include "NoteModel.h"
#include <algorithm>
#include <cmath>
#include <set>

using namespace juce;
const Identifier NoteModel::kNotes{"NOTES"};

namespace {
const Identifier kNote{"N"}, kId{"id"}, kStart{"start"}, kLength{"len"}, kPitch{"pitch"}, kCents{"cents"}, kMode{"mode"},
    kLyric{"lyric"}, kPhonemes{"ph"}, kAlternate{"alt"}, kVelocity{"vel"}, kVibDepth{"vibDepth"}, kVibRate{"vibRate"}, kGlide{"glide"};

bool byStart(const rv::Note& a, const rv::Note& b) { return a.startPpq < b.startPpq; }
double endOf(const rv::Note& n) { return n.startPpq + n.lengthPpq; }

void write(ValueTree t, const rv::Note& n, UndoManager* u) {
    t.setProperty(kId, int64(n.id), u);
    t.setProperty(kStart, n.startPpq, u);
    t.setProperty(kLength, n.lengthPpq, u);
    t.setProperty(kPitch, n.midiPitch, u);
    t.setProperty(kMode, n.mode == rv::NoteMode::Speak ? "speak" : "sing", u);
    t.setProperty(kLyric, String::fromUTF8(n.lyric.c_str()), u);
    // Settings at their defaults are left out, which keeps saved projects small.
    const rv::Note d;
    auto opt = [&](const Identifier& k, const var& v, bool isDefault) { if (isDefault) t.removeProperty(k, u); else t.setProperty(k, v, u); };
    opt(kPhonemes, String(rv::toString(n.phonemeOverride)), n.phonemeOverride.empty());
    opt(kAlternate, n.pronunciationIndex, n.pronunciationIndex == d.pronunciationIndex);
    opt(kCents, n.centsOffset, exactlyEqual(n.centsOffset, d.centsOffset));
    opt(kVelocity, n.velocity, exactlyEqual(n.velocity, d.velocity));
    opt(kVibDepth, n.vibratoDepth, exactlyEqual(n.vibratoDepth, d.vibratoDepth));
    opt(kVibRate, n.vibratoRate, exactlyEqual(n.vibratoRate, d.vibratoRate));
    opt(kGlide, n.glideMs, exactlyEqual(n.glideMs, d.glideMs));
}

rv::Note read(const ValueTree& t) {
    rv::Note n;
    auto num = [&](const Identifier& k, float d, float lo, float hi) {
        const double v = t.getProperty(k, d);
        return std::isfinite(v) ? float(jlimit(double(lo), double(hi), v)) : d;
    };
    n.id = uint64_t(int64(t.getProperty(kId, 0)));
    n.startPpq = t.getProperty(kStart, 0.0);
    n.lengthPpq = t.getProperty(kLength, 0.0);
    n.midiPitch = jlimit(0, 127, int(t.getProperty(kPitch, n.midiPitch)));
    n.mode = t.getProperty(kMode).toString() == "speak" ? rv::NoteMode::Speak : rv::NoteMode::Sing;
    n.lyric = t.getProperty(kLyric).toString().toStdString();
    try { n.phonemeOverride = rv::parsePhonemes(t.getProperty(kPhonemes).toString().toStdString()); }
    catch (const std::exception&) { n.phonemeOverride.clear(); }
    n.pronunciationIndex = jmax(0, int(t.getProperty(kAlternate, 0)));
    n.centsOffset = num(kCents, n.centsOffset, -100, 100);
    n.velocity = num(kVelocity, n.velocity, 0, 1);
    n.vibratoDepth = num(kVibDepth, n.vibratoDepth, 0, 1200);
    n.vibratoRate = num(kVibRate, n.vibratoRate, 0.1f, 20);
    n.glideMs = num(kGlide, n.glideMs, 0, 5000);
    return n;
}

// Sorts, drops impossible notes and removes overlaps: a later note shortens an earlier one.
std::vector<rv::Note> tidy(std::vector<rv::Note> in) {
    std::stable_sort(in.begin(), in.end(), byStart);
    std::vector<rv::Note> out;
    for (auto& n : in) {
        if (!std::isfinite(n.startPpq) || !std::isfinite(n.lengthPpq) || n.startPpq < 0 || n.lengthPpq < NoteModel::kMinLength / 2) continue;
        while (!out.empty() && n.startPpq - out.back().startPpq < NoteModel::kMinLength / 2) out.pop_back();
        if (!out.empty()) out.back().lengthPpq = jmin(out.back().lengthPpq, n.startPpq - out.back().startPpq);
        out.push_back(std::move(n));
    }
    return out;
}
} // namespace

NoteModel::NoteModel() : undo(200000, 100) { tree.addListener(this); }

ValueTree NoteModel::toTree(const std::vector<rv::Note>& notes) {
    ValueTree t{kNotes};
    for (auto& n : notes) { ValueTree c{kNote}; write(c, n, nullptr); t.appendChild(c, nullptr); }
    return t;
}

std::vector<rv::Note> NoteModel::toNotes(const ValueTree& t) {
    std::vector<rv::Note> out;
    for (const auto& c : t) if (c.hasType(kNote)) out.push_back(read(c));
    return tidy(std::move(out));
}

ValueTree NoteModel::find(uint64_t id) const { return id == 0 ? ValueTree{} : tree.getChildWithProperty(kId, int64(id)); }

void NoteModel::load(const ValueTree& source) {
    auto ns = toNotes(source);
    std::set<uint64_t> seen;
    uint64_t next = 1;
    for (auto& n : ns) if (n.id < (uint64_t(1) << 53)) next = jmax(next, n.id + 1);
    for (auto& n : ns) if (n.id == 0 || n.id >= (uint64_t(1) << 53) || !seen.insert(n.id).second) seen.insert(n.id = next++);
    tree.removeAllChildren(nullptr);
    const auto fresh = toTree(ns);
    for (const auto& c : fresh) tree.appendChild(c.createCopy(), nullptr);
    undo.clearUndoHistory();
    changed();
}

NoteModel::Ids NoteModel::place(std::vector<rv::Note> winners, const String& name) {
    winners = tidy(std::move(winners));
    Ids ids;
    if (winners.empty()) return ids;
    step(name);
    uint64_t next = 1;
    for (const auto& c : tree) next = jmax(next, uint64_t(int64(c[kId])) + 1);
    std::set<uint64_t> ours;
    for (auto& w : winners) {
        if (!find(w.id).isValid() || ours.count(w.id)) w.id = next++;
        ours.insert(w.id);
        ids.push_back(w.id);
    }
    for (auto o : notes()) {
        if (ours.count(o.id)) continue;
        const double start = o.startPpq, end = endOf(o);
        for (auto& w : winners) {
            if (endOf(w) <= o.startPpq || w.startPpq >= endOf(o)) continue;
            if (o.startPpq < w.startPpq) o.lengthPpq = w.startPpq - o.startPpq;
            else { const double e = endOf(o); o.startPpq = endOf(w); o.lengthPpq = e - o.startPpq; }
            if (o.lengthPpq < kMinLength / 2) break;
        }
        auto t = find(o.id);
        if (o.lengthPpq < kMinLength / 2) tree.removeChild(t, &undo);
        else if (!exactlyEqual(o.startPpq, start) || !exactlyEqual(endOf(o), end)) write(t, o, &undo);
    }
    for (auto& w : winners) {
        if (auto t = find(w.id); t.isValid()) write(t, w, &undo);
        else { ValueTree c{kNote}; write(c, w, nullptr); tree.appendChild(c, &undo); }
    }
    return ids;
}

void NoteModel::update(const std::vector<rv::Note>& ns, const String& name, bool sameStep) {
    if (!sameStep) step(name);
    for (auto n : ns)
        if (auto t = find(n.id); t.isValid()) { n.startPpq = t[kStart]; n.lengthPpq = t[kLength]; write(t, n, &undo); }
}

NoteModel::Ids NoteModel::replaceRange(std::vector<rv::Note> ns, const String& name) {
    ns = tidy(std::move(ns));
    if (ns.empty()) return {};
    Group g(*this, name);
    // One note over the whole range pushes everything else out of it.
    rv::Note all;
    all.startPpq = ns.front().startPpq;
    all.lengthPpq = endOf(ns.back()) - all.startPpq;
    remove(place({all}));
    for (auto& n : ns) n.id = 0;
    return place(std::move(ns));
}

void NoteModel::remove(const Ids& ids) {
    step("Delete notes");
    for (auto id : ids) if (auto t = find(id); t.isValid()) tree.removeChild(t, &undo);
}

void NoteModel::clear() { step("Delete all notes"); tree.removeAllChildren(&undo); }

void NoteModel::setLyric(uint64_t id, const String& text) {
    auto t = find(id);
    if (!t.isValid() || t[kLyric].toString() == text) return;
    step("Edit lyric");
    t.setProperty(kLyric, text, &undo);
    t.removeProperty(kPhonemes, &undo);
    t.removeProperty(kAlternate, &undo);
}

void NoteModel::insertTime(double at, double length) {
    if (!(length > 0)) return;
    step("Insert time");
    for (const auto& n : notes()) if (n.startPpq >= at) find(n.id).setProperty(kStart, n.startPpq + length, &undo);
}

void NoteModel::deleteTime(double at, double length) {
    if (!(length > 0)) return;
    step("Delete time");
    const auto moved = [&](double t) { return t <= at ? t : jmax(at, t - length); };
    for (auto n : notes()) {
        const double s = moved(n.startPpq), e = moved(endOf(n));
        auto t = find(n.id);
        if (e - s < kMinLength / 2) { tree.removeChild(t, &undo); continue; }
        // Untouched lengths are not recalculated, so rounding errors cannot build up.
        if (endOf(n) > at && n.startPpq < at + length) t.setProperty(kLength, e - s, &undo);
        t.setProperty(kStart, s, &undo);
    }
}

String NoteModel::toClipboard(std::vector<rv::Note> ns) {
    ns = tidy(std::move(ns));
    if (ns.empty()) return {};
    const double from = ns[0].startPpq;
    for (auto& n : ns) n.startPpq -= from;
    return toTree(ns).toXmlString();
}

NoteModel::Ids NoteModel::paste(const String& text, double at) {
    if (!text.contains("<" + kNotes.toString())) return {};
    auto ns = toNotes(ValueTree::fromXml(text));
    for (auto& n : ns) { n.id = 0; n.startPpq += at; }
    return place(std::move(ns), "Paste notes");
}

std::vector<rv::Note> NoteModel::withPlaceholders(std::vector<rv::Note> ns) {
    for (auto& n : ns) if (isBlank(n)) n.lyric = kPlaceholder;
    return ns;
}
