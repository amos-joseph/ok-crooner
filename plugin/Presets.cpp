#include "Presets.h"
using namespace juce;

static const char* const kExtension = ".okcrooner";

static std::vector<Preset> builtIns() {
    return {{"Default", {}, true},
            {"Clean", {{"voice", 1}}, true},
            {"Giant", {{"size", 75}, {"gender", -50}, {"brightness", -15}, {"consonants", 25}, {"intonation", 80}}, true},
            {"Tiny", {{"size", -70}, {"gender", 40}, {"brightness", 15}, {"consonants", -25}, {"intonation", 140}}, true},
            {"Whisper", {{"breath", 100}, {"consonants", 10}}, true},
            {"Monotone", {{"intonation", 0}, {"brightness", 35}, {"consonants", -15}}, true},
            {"Old Radio", {{"size", -20}, {"brightness", 75}, {"breath", 30}, {"consonants", 10}, {"intonation", 120}}, true},
            {"Overexcited", {{"size", -15}, {"brightness", 40}, {"consonants", -30}, {"intonation", 260}, {"vibrato", 50}, {"glide", 60}}, true},
            {"Feminine", {{"gender", 100}, {"breath", 10}, {"intonation", 130}}, true},
            {"Androgynous", {{"gender", 45}, {"breath", 6}, {"intonation", 110}}, true}};
}

const StringArray& PresetBank::ids() {
    static const StringArray all{"voice", "size", "gender", "brightness", "breath", "consonants", "intonation", "vibrato", "glide"};
    return all;
}

File PresetBank::defaultFolder() { return File::getSpecialLocation(File::userDocumentsDirectory).getChildFile("OK Crooner").getChildFile("Presets"); }

void PresetBank::rescan() {
    list = builtIns();
    auto files = dir.findChildFiles(File::findFiles, false, String("*") + kExtension);
    std::sort(files.begin(), files.end(), [](const File& a, const File& b) { return a.getFileName().compareNatural(b.getFileName()) < 0; });
    for (auto& f : files) {
        if (f.getSize() > 65536) continue; // not one of ours
        auto xml = parseXML(f);
        if (!xml || !xml->hasTagName("OKCROONER_PRESET")) continue;
        Preset p;
        p.name = f.getFileNameWithoutExtension(); // so that renaming the file renames the preset
        if (find(p.name)) continue;               // a built-in name
        for (auto* e : xml->getChildWithTagNameIterator("PARAM")) {
            const auto v = e->getDoubleAttribute("value");
            if (ids().contains(e->getStringAttribute("id")) && std::isfinite(v)) p.values[e->getStringAttribute("id")] = float(v);
        }
        list.push_back(std::move(p));
    }
}

const Preset* PresetBank::find(const String& name) const {
    for (auto& p : list) if (p.name.equalsIgnoreCase(name)) return &p;
    return nullptr;
}

float PresetBank::wanted(const Preset& p, const String& id) const {
    auto& param = *state.getParameter(id);
    const auto it = p.values.find(id);
    if (it == p.values.end()) return param.getDefaultValue();
    const auto range = param.getNormalisableRange().getRange();
    return param.convertTo0to1(jlimit(range.getStart(), range.getEnd(), it->second));
}

void PresetBank::apply(const Preset& p) {
    for (auto& id : ids()) {
        auto& param = *state.getParameter(id);
        const float to = wanted(p, id);
        if (approximatelyEqual(param.getValue(), to)) continue;
        param.beginChangeGesture();
        param.setValueNotifyingHost(to);
        param.endChangeGesture();
    }
}

bool PresetBank::matches(const Preset& p) const {
    for (auto& id : ids()) if (std::abs(state.getParameter(id)->getValue() - wanted(p, id)) > 1e-3f) return false;
    return true;
}

String PresetBank::guess() const {
    for (auto& p : list) if (p.builtIn && matches(p)) return p.name;
    return "Default";
}

String PresetBank::cleanName(const String& typed) {
    // Windows ignores dots and spaces at the end of a file name.
    return File::createLegalFileName(typed.trim()).substring(0, 40).trim().trimCharactersAtEnd(". ").trimCharactersAtStart(". ");
}

String PresetBank::save(const String& typed) {
    const auto name = cleanName(typed);
    if (name.isEmpty()) return "Type a name for the preset.";
    if (auto* p = find(name); p && p->builtIn) return "\"" + p->name + "\" is a built-in preset. Choose another name.";
    if (!dir.createDirectory()) return "Could not create the folder " + dir.getFullPathName();
    XmlElement xml("OKCROONER_PRESET");
    xml.setAttribute("version", 1);
    for (auto& id : ids()) {
        auto& param = *state.getParameter(id);
        auto* e = xml.createNewChildElement("PARAM");
        e->setAttribute("id", id);
        e->setAttribute("value", double(param.convertFrom0to1(param.getValue())));
    }
    if (!xml.writeTo(dir.getChildFile(name + kExtension))) return "Could not save the preset in " + dir.getFullPathName();
    rescan();
    return find(name) ? String() : "Windows does not allow that name. Choose another.";
}

bool PresetBank::remove(const String& name) {
    auto* p = find(name);
    if (!p || p->builtIn) return false;
    const bool gone = dir.getChildFile(p->name + kExtension).moveToTrash();
    rescan();
    return gone;
}
