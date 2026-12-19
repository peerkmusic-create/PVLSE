#include "HybridIO.h"
#include "LibraryDiscovery.h"
#include "CompatibilityDSP.h"
#include <map>
#include <regex>
using namespace juce;
using namespace wave;
namespace {
var get(const var &o, const String &k) {
  auto *d = o.getDynamicObject();
  return d ? d->getProperty(Identifier(k)) : var();
}
var pp(const var &o) { return get(o, "plainParams"); }
float num(const var &o, const String &k, float f = 0) {
  auto v = get(o, k);
  return v.isInt() || v.isInt64() || v.isDouble() || v.isBool() ? (float)v : f;
}
String str(const var &o, const String &k, String f = {}) {
  auto v = get(o, k);
  return v.isString() ? v.toString() : f;
}
int oscMap(int i) { return i == 3 ? 4 : i == 4 ? 3 : i; }
int filterType(String s) {
  s = s.toLowerCase();
  if (s.contains("snh"))
    return 11;
  if (s.contains("notch") || s.startsWith("n"))
    return 5;
  if (s.startsWith("bp") || s.startsWith("b"))
    return 4;
  if (s.startsWith("h") || s.startsWith("hp"))
    return s.contains("24") ? 3 : 2;
  if (s.contains("18"))
    return 9;
  if (s.contains("24"))
    return 1;
  if (s.endsWith("6"))
    return 8;
  return 0;
}
int warpMode(String s) {
  if (s == "kSync")
    return 1;
  if (s == "kBendPos")
    return 2;
  if (s == "kBendNeg")
    return 3;
  if (s == "kBendPosNeg")
    return 4;
  if (s == "kPWM")
    return 5;
  if (s.startsWith("kPD_"))
    return 6;
  if (s.startsWith("kFM_"))
    return 7;
  if (s.startsWith("kAM_"))
    return 8;
  if (s.startsWith("kRM_") || s.startsWith("kRing"))
    return 9;
  if (s.containsIgnoreCase("fold") || s == "kDLM")
    return 10;
  if (s.containsIgnoreCase("asym"))
    return 11;
  if (s.containsIgnoreCase("mirror"))
    return 12;
  if (s.containsIgnoreCase("quant"))
    return 13;
  if (s.containsIgnoreCase("dist"))
    return 14;
  return 0;
}
std::vector<float> floats(const var &v, size_t max) {
  std::vector<float> r;
  if (!v.isArray())
    return r;
  if ((size_t)v.size() > max)
    throw std::runtime_error("Datos de audio demasiado grandes");
  r.reserve(v.size());
  for (auto &n : *v.getArray()) {
    if (!n.isDouble() && !n.isInt() && !n.isInt64())
      throw std::runtime_error("Muestra no numerica");
    float x = (float)n;
    if (!std::isfinite(x) || std::abs(x) > 16)
      throw std::runtime_error("Muestra fuera de rango");
    r.push_back(x);
  }
  return r;
}
String relative(String s) {
  s = s.replaceCharacter('\\', '/');
  while (s.startsWithChar('/'))
    s = s.substring(1);
  if (StringArray::fromTokens(s, "/", "").contains("..") || s.containsChar(':'))
    throw std::runtime_error("Ruta externa no relativa");
  return s;
}
File resolve(const File &preset, const File &root, String ref,
             bool sample = false, bool noise = false) {
  try {
    while (ref.startsWith("../"))
      ref = ref.substring(3);
    ref = relative(ref);
  } catch (...) {
    return {};
  }
  if (ref.isEmpty())
    return {};
  Array<File> roots;
  if (root != File())
    roots.add(root);
  auto d = preset.getParentDirectory();
  for (int i = 0; i < 5; i++) {
    roots.addIfNotAlreadyThere(d);
    if (d == d.getParentDirectory())
      break;
    d = d.getParentDirectory();
  }
  auto docs = File::getSpecialLocation(File::userDocumentsDirectory);
  roots.add(docs.getChildFile("Xfer/Serum Presets"));
  roots.add(docs.getChildFile("Xfer/Serum 2 Presets"));
  StringArray prefixes{"",
                       "Tables/",
                       "Noises/",
                       "Samples/",
                       "Multisamples/",
                       "Multisamples/Factory/",
                       "Impulses/",
                       "04_RESOURCES/Impulses/",
                       "Serum Presets/Tables/",
                       "Serum Presets/Noises/",
                       "Serum 2 Presets/Tables/",
                       "Serum 2 Presets/Noises/",
                       "Serum 2 Presets/Samples/",
                       "Peerk_WAVE_Resources/Tables/",
                       "Peerk_WAVE_Resources/Noises/",
                       "Peerk_WAVE_Resources/Samples/"};
  for (auto &r : roots)
    for (auto &p : prefixes) {
      auto f = r.getChildFile(p + ref);
      if (f.existsAsFile())
        return f;
      if (sample && f.hasFileExtension("wav;aif;aiff")) {
        auto flac = f.withFileExtension("flac");
        if (flac.existsAsFile())
          return flac;
      }
    }
  return discoveredResource(ref);
}
std::shared_ptr<SampleData> sampleFromVar(const var &v, String name, float sr) {
  auto s = std::make_shared<SampleData>();
  s->name = name.toStdString();
  s->rate = sr;
  auto data = v;
  if (v.getDynamicObject() != nullptr) {
    data = get(v, "data");
    s->rate = num(v, "sampleRate", sr);
    s->name = str(v, "table_name", name).toStdString();
  }
  if (data.isArray() && data.size() && data[0].isArray()) {
    s->left = floats(data[0], 6000000);
    if (data.size() > 1)
      s->right = floats(data[1], 6000000);
  } else
    s->left = floats(data, 6000000);
  if (s->left.empty())
    return {};
  if (!s->right.empty() && s->left.size() != s->right.size())
    throw std::runtime_error("Canales de distinta longitud");
  if (s->rate < 8000 || s->rate > 384000)
    throw std::runtime_error("Frecuencia de muestreo invalida");
  return s;
}
void readMultisample(const var &detail, HybridOsc &osc, ImportResult &result,
                     const File &preset, const File &root) {
  String sfz = str(detail, "embedded_sfz"),
         ref = str(detail, "sfzPathRelative");
  File sfzFile;
  if (sfz.isEmpty()) {
    sfzFile = resolve(preset, root, ref, true);
    if (sfzFile != File() && sfzFile.getSize() < 1024 * 1024)
      sfz = sfzFile.loadFileAsString();
  }
  if (sfz.isEmpty()) {
    result.missing.addIfNotAlreadyThere("SFZ / " + ref);
    return;
  }
  if (sfz.length() > 1024 * 1024)
    throw std::runtime_error("SFZ demasiado grande");
  auto audio = get(detail, "embedded_audio");
  std::map<std::string, String> global, group, current;
  std::map<std::string, std::shared_ptr<SampleData>> cache;
  std::string section;
  auto finish = [&] {
    if (section != "region")
      return;
    if (osc.regions.size() >= 128)
      throw std::runtime_error("SFZ supera 128 regiones");
    auto text = [&](const char *key, String fallback = {}) {
      auto it = current.find(key);
      return it == current.end() ? fallback : it->second;
    };
    auto number = [&](const char *key, float d) {
      auto value = text(key);
      return value.isEmpty() ? d : value.getFloatValue();
    };
    String path = text("sample").unquoted().replaceCharacter('\\', '/');
    if (path.isEmpty())
      return;
    auto found = cache.find(path.toStdString());
    std::shared_ptr<SampleData> sample;
    if (found != cache.end())
      sample = found->second;
    else {
      sample = sampleFromVar(get(audio, path), path, 44100);
      if (!sample) {
        File file;
        if (sfzFile != File() && !path.contains("..") &&
            !path.containsChar(':')) {
          auto relative = sfzFile.getSiblingFile(path);
          if (relative.existsAsFile())
            file = relative;
        }
        if (file == File())
          file = resolve(preset, root, path, true);
        if (file != File())
          sample = readAudioSample(file);
      }
      if (sample)
        cache[path.toStdString()] = sample;
    }
    if (!sample) {
      result.missing.addIfNotAlreadyThere("SFZ SAMPLE / " + path);
      return;
    }
    SampleRegion r;
    r.sample = sample;
    r.low = jlimit(0, 127, (int)number("lokey", 0));
    r.high = jlimit(r.low, 127, (int)number("hikey", 127));
    r.root = jlimit(0, 127, (int)number("pitch_keycenter", 60));
    if (current.count("key"))
      r.low = r.high = r.root = jlimit(0, 127, (int)number("key", 60));
    r.lowVelocity = jlimit(0, 127, (int)number("lovel", 0));
    r.highVelocity = jlimit(r.lowVelocity, 127, (int)number("hivel", 127));
    r.gain = std::pow(10.f, clamp(number("volume", 0), -96, 24) / 20);
    r.tune = clamp(number("tune", 0), -1200, 1200) * .01f +
             clamp(number("transpose", 0), -96, 96);
    r.pan = clamp(number("pan", 0) * .01f, -1, 1);
    r.offset = clamp(number("offset", 0), 0, (float)sample->left.size() - 1);
    r.end = clamp(number("end", (float)sample->left.size() - 1) + 1,
                  (float)r.offset + 1, (float)sample->left.size());
    r.loopStart = clamp(number("loop_start", (float)r.offset), (float)r.offset,
                        (float)r.end - 1);
    r.loopEnd = clamp(number("loop_end", (float)r.end - 1) + 1,
                      (float)r.loopStart + 1, (float)r.end);
    r.loop = text("loop_mode").startsWith("loop_");
    osc.regions.push_back(r);
  };
  String cleaned;
  for (auto line : StringArray::fromLines(sfz)) {
    line = line.upToFirstOccurrenceOf("//", false, false);
    cleaned += line + "\n";
  }
  std::string data = cleaned.toStdString();
  std::regex tag("<([^>]+)>");
  std::regex opcode("([A-Za-z_][A-Za-z0-9_]*)\\s*=");
  std::vector<std::pair<size_t, std::string>> sections;
  for (std::sregex_iterator it(data.begin(), data.end(), tag), end; it != end;
       ++it)
    sections.push_back({(size_t)it->position(), it->str()});
  for (size_t k = 0; k < sections.size(); k++) {
    finish();
    section = sections[k].second.substr(1, sections[k].second.size() - 2);
    size_t start = sections[k].first + sections[k].second.size(),
           end = k + 1 < sections.size() ? sections[k + 1].first : data.size();
    auto part = data.substr(start, end - start);
    current = section == "global"  ? std::map<std::string, String>{}
              : section == "group" ? global
                                   : group;
    std::vector<std::smatch> matches;
    for (std::sregex_iterator it(part.begin(), part.end(), opcode), last;
         it != last; ++it)
      matches.push_back(*it);
    for (size_t i = 0; i < matches.size(); i++) {
      size_t at = matches[i].position() + matches[i].length(),
             stop = i + 1 < matches.size() ? matches[i + 1].position()
                                           : part.size();
      current[matches[i][1].str()] = String(part.substr(at, stop - at)).trim();
    }
    if (section == "global")
      global = group = current;
    else if (section == "group")
      group = current;
  }
  finish();
  result.notes.add(
      "Multisample SFZ: " + String((int)osc.regions.size()) +
      " regiones, limites de nota/velocidad, afinacion y bucles. Seleccion de "
      "una region por voz; envolventes/round-robin SFZ no reproducidos.");
}

NoteClip readClip(const var &data, bool arp) {
  NoteClip out;
  out.name = str(data, "name", arp ? "Arp" : "Clip").toStdString();
  auto c = get(data, "clip"), p = pp(data), notes = get(c, "notes");
  float start = num(c, "regionStartBeats", 0),
        end = num(c, "regionEndBeats", 0);
  out.noteGate = num(p, "kParamNoteGate", 1) > .5f;
  out.transpose = clamp(num(p, "kParamTranspose", 0), -48, 48);
  out.gate = clamp(num(p, "kParamGate", 100) * .01f, .01f, 4);
  if (notes.isArray()) {
    if (notes.size() > 8192)
      throw std::runtime_error("Clip supera 8192 notas");
    for (auto &v : *notes.getArray()) {
      if (num(v, "muted", 0) > .5f)
        continue;
      ClipNote n;
      n.at = num(v, "timeStamp", 0) - start;
      n.duration = num(v, "length", .25f);
      n.note = (int)num(v, "noteNum", arp ? 0 : 60);
      auto a = get(v, "attributes");
      if (a.isArray()) {
        if (a.size() > 0)
          n.velocity = (float)a[0];
        if (a.size() > 1)
          n.chance = (float)a[1];
      }
      if (!std::isfinite(n.at) || !std::isfinite(n.duration) ||
          !std::isfinite(n.velocity) || !std::isfinite(n.chance))
        throw std::runtime_error("Nota de clip no finita");
      if (n.at < 0 || n.at > 1024 || n.duration <= 0 ||
          n.at + n.duration > 2048)
        continue;
      n.note = jlimit(arp ? -128 : 0, 127, n.note);
      n.velocity = clamp(n.velocity, 0, 1);
      n.chance = clamp(n.chance, 0, 1);
      out.notes.push_back(n);
    }
  }
  if (end <= start) {
    end = start + 4;
    for (auto &n : out.notes)
      end = std::max(end, start + std::ceil(n.at + n.duration));
  }
  out.length = clamp(end - start, .015625f, 1024);
  std::stable_sort(out.notes.begin(), out.notes.end(),
                   [](auto &a, auto &b) { return a.at < b.at; });
  return out;
}
void importClips(const var &tree, ImportResult &r, HybridPatch &h) {
  for (int i = 0; i < 12; i++) {
    h.clips[i] = readClip(get(tree, "MidiClip" + String(i)), false);
    h.arps[i] = readClip(get(tree, "ArpClip" + String(i)), true);
  }
  auto cp = pp(get(tree, "ClipPlayer0")), ap = pp(get(tree, "Arp0"));
  bool clip = num(cp, "kParamEnabled", num(cp, "kParamEnable", 0)) > .5f,
       arp = num(ap, "kParamEnabled", num(ap, "kParamEnable", 0)) > .5f;
  if (clip || arp) {
    int slot = jlimit(
        0, 11,
        (int)num(clip ? cp : ap,
                 clip ? "kParamSpanKeyboardClip" : "kParamActiveClip", 0));
    auto &pattern = clip ? h.clips[slot] : h.arps[slot];
    if (!pattern.notes.empty()) {
      r.values[ClipEnable] = 1;
      r.values[ClipBankMode] = clip ? 0 : 1;
      r.values[ClipSlot] = (float)slot;
      r.values[SeqEnable] = 0;
      r.values[ClipPoly] = str(pp(get(tree, "MidiClip" + String(slot))),
                               "kParamSpanKeyboardMode") == "Poly"
                               ? 1
                               : 0;
      r.notes.add(
          "Patron " + String(clip ? "MIDI" : "ARP") +
          " activo: " + String((int)pattern.notes.size()) + " notas, " +
          String(pattern.length) +
          " beats. Importados tiempos, duraciones, velocidad y probabilidad.");
    } else
      r.notes.add("Patron activo sin notas explicitas: arpegiador algoritmico "
                  "o seleccion de slot no trasladados.");
    r.notes.add("Clips/ARP parciales: sin expresion por nota, strum, ratchets, "
                "cuantizacion de lanzamiento, escalas ni encadenamiento.");
  }
}

void put(ImportResult &r, int id, float n) {
  auto &s = specs()[id];
  r.values[id] = clamp(n, s.lo, s.hi);
  if (std::abs(r.values[id] - n) > .01f)
    r.notes.addIfNotAlreadyThere(String(s.name) + ": rango limitado.");
}
void routes(ImportResult &r, const var &tree, HybridPatch &hp) {
  for (int i = 0; i < 64; i++) {
    auto m = get(tree, "ModSlot" + String(i)), source = get(m, "source");
    if (!source.isArray() || source.size() < 1 || (int)source[0] == 0)
      continue;
    ModRoute route;
    route.source = (int)source[0];
    route.aux = source.size() > 1 ? (int)source[1] : 0;
    auto p = pp(m);
    route.amount = num(p, "kParamAmount", 0) * .01f;
    route.bipolar = num(p, "kParamBipolar", num(p, "kParamType", 0)) > .5f;
    String type = str(m, "destModuleTypeString"),
           key = str(m, "destModuleParamName");
    int id = (int)num(m, "destModuleID", 0);
    route.label = (type + String(id) + " / " + key).toStdString();
    if (type == "Oscillator" && id < 5) {
      int b = oscMap(id) * 12;
      if (key == "kParamVolume")
        route.dest = b;
      if (key == "kParamPan")
        route.dest = b + 1;
      if (key == "kParamFine") {
        route.dest = b + 2;
        route.scale = 2;
      }
      if (key == "kParamPitch") {
        route.dest = b + 2;
        route.scale = 24;
      }
      if (key == "kParamCoarsePit") {
        route.dest = b + 2;
        route.scale = 128;
      }
      if (key == "kParamOctave") {
        route.dest = b + 2;
        route.scale = 96;
      }
      if (key == "kParamDetune")
        route.dest = b + 4;
      if (key == "kParamDetuneWid")
        route.dest = b + 5;
    }
    if ((type == "WTOsc" || type == "SampleOsc" || type == "GranularOsc" ||
         type == "SpectralOsc") &&
        id < 4) {
      int b = id * 12;
      if (key == "kParamTablePos")
        route.dest = b + 3;
      if (key == "kParamWarp")
        route.dest = b + 6;
      if (key == "kParamWarp2")
        route.dest = b + 7;
      if (key == "kParamInitialPhase")
        route.dest = b + 8;
      if (key == "kParamRandomPhase")
        route.dest = b + 9;
    }
    if (type == "VoiceFilter" && id < 2) {
      int b = HMFilter + id * 6;
      if (key == "kParamFreq")
        route.dest = b + 1;
      if (key == "kParamReso")
        route.dest = b + 2;
      if (key == "kParamDrive")
        route.dest = b + 3;
      if (key == "kParamWet")
        route.dest = b + 4;
    }
    if (type == "Env" && id < 4) {
      int b = HMEnv + id * 8;
      StringArray names{"kParamAttack",  "kParamHold",    "kParamDecay",
                        "kParamSustain", "kParamRelease", "kParamCurve1",
                        "kParamCurve2",  "kParamCurve3"};
      int n = names.indexOf(key);
      if (n >= 0)
        route.dest = b + n;
    }
    if (type == "LFO" && key == "kParamRate" && id < 10) {
      route.dest = HMLfo + id;
      route.scale = 8;
    }
    if (type == "Global") {
      if (key == "kParamPortamentoTime")
        route.dest = HMGlobal + 3;
      if (key == "kParamVoiceAmp")
        route.dest = HMGlobal;
      if (key == "kParamMasterTune") {
        route.dest = HMGlobal + 1;
        route.scale = 128;
      }
      if (key == "kParamMasterVolume")
        route.dest = HMGlobal + 2;
    }
    if (type.startsWith("FX")) {
      int index = -1;
      for (size_t f = 0; f < hp.fx.size(); f++)
        if (hp.fx[f].type == type.toStdString() && hp.fx[f].instance == id) {
          index = (int)f;
          break;
        }
      if (index >= 0) {
        int b = HMFX + index * 16;
        if (key == "kParamWet" || key == "kParamDimEWet")
          route.dest = b;
        if (key == "kParamDrive") {
          route.dest = b + 1;
          route.scale = 24;
        }
        if (key == "kParamFreq" || key == "kParamFreq1" || key == "kParamHPF") {
          route.dest = b + 3;
          route.scale = 1;
        }
        if (key == "kParamReso" || key == "kParamReso1") {
          route.dest = b + 4;
          route.scale = type == "FXEQ" ? 10 : 1;
        }
        if (key == "kParamGain1") {
          route.dest = b + 5;
          route.scale = 48;
        }
        if (key == "kParamFreq2") {
          route.dest = b + 6;
          route.scale = 1;
        }
        if (key == "kParamReso2") {
          route.dest = b + 7;
          route.scale = 10;
        }
        if (key == "kParamGain2") {
          route.dest = b + 8;
          route.scale = 48;
        }
        if (key == "kParamRate") {
          route.dest = b + 9;
          route.scale = 10;
        }
        if (key == "kParamFeedback")
          route.dest = b + 10;
        if (key == "kParamSize" && type != "FXConv")
          route.dest = b + 11;
        if (key == "kParamLevelOut") {
          route.dest = b + 15;
          route.scale = 1;
        }
        if (key == "kParamMakeup" && type == "FXComp") {
          route.dest = b + 8;
          route.scale = 48;
        }
      }
    }
    auto supported = [](int s) {
      return s >= 0 && s <= 38 || s >= 49 && s <= 52 || s == 55 || s == 59;
    };
    if (route.dest < 0 || !supported(route.source) || !supported(route.aux)) {
      r.notes.add("Modulacion no trasladada: " + String(route.label) +
                  " (fuente " + String(route.source) + ").");
      continue;
    }
    if (route.dest == HMGlobal + 3)
      r.values[GlideOn] = 1;
    hp.routes.push_back(route);
  }
}
void effects(ImportResult &r, const var &tree, HybridPatch &hp,
             const File &preset = {}, const File &root = {}) {
  std::map<std::string, int> ids;
  for (int bus = 0; bus < 3; bus++) {
    auto rack = get(tree, "FXRack" + String(bus)), list = get(rack, "FX");
    if (!list.isArray())
      continue;
    for (auto &entry : *list.getArray()) {
      if (hp.fx.size() >= 48) {
        r.notes.add("Limite de 48 efectos alcanzado.");
        break;
      }
      auto *obj = entry.getDynamicObject();
      if (!obj)
        continue;
      for (auto &kv : obj->getProperties()) {
        String type = kv.name.toString();
        if (!type.startsWith("FX") || !kv.value.isObject())
          continue;
        FxSpec f;
        f.type = type.toStdString();
        f.name = f.type;
        f.bus = bus;
        f.instance = bus * 100 + (&entry - list.getArray()->begin());
        f.serumMix = true; f.logarithmicFrequencyMod = true;
        auto p = pp(kv.value);
        f.enabled = num(p, "kParamEnable", 1) > .5f;
        f.p[0] = clamp(num(p, "kParamWet", 100) / 100, 0, 1);
        f.outputKnob = clamp(num(p, "kParamLevelOut", .5f), 0, 1);
        f.p[15] = 40 * std::log10(std::max(.000001f, 2 * f.outputKnob));
        f.p[3] = (type == "FXFilter" || type == "FXDistortion")
                     ? 8 * std::pow(22050.f / 8,
                                    clamp(num(p, "kParamFreq", 1), 0, 1))
                     : num(p, "kParamFreq", 1000);
        f.p[4] = num(p, "kParamReso", 10) * .01f;
        f.p[9] = num(p, "kParamRate", .25f);
        f.p[10] = num(p, "kParamFeedback", 0) * .01f;
        if (type == "FXDistortion") {
          f.p[1] = num(p, "kParamDrive", 0) * .36f;
          auto mode = str(p, "kParamMode", "kTube");
          f.p[2] = mode.containsIgnoreCase("hard")    ? 1
                   : mode.containsIgnoreCase("sin")   ? 2
                   : mode.containsIgnoreCase("fold")  ? 3
                   : mode.containsIgnoreCase("quant") ? 4
                                                      : 0;
        } else if (type == "FXFilter") {
          f.p[1] = num(p, "kParamDrive", 0) * .24f;
          f.p[2] = (float)filterType(str(p, "kParamType", "MgL12"));
        } else if (type == "FXEQ") {
          f.p[0] = 1;
          f.p[1] = num(p, "kParamType1", 0);
          f.p[2] = num(p, "kParamType2", 0) == 0 ? 3 : num(p, "kParamType2", 0) == 1 ? 1 : 4;
          f.p[3] = num(p, "kParamFreq1", 200);
          f.p[4] = .2f + num(p, "kParamReso1", 50) * .1f;
          f.p[5] = num(p, "kParamGain1", 0);
          f.p[6] = num(p, "kParamFreq2", 4000);
          f.p[7] = .2f + num(p, "kParamReso2", 50) * .1f;
          f.p[8] = num(p, "kParamGain2", 0);
        } else if (type == "FXComp") {
          f.p[2] = num(p, "kParamMultiband", 0);
          f.p[11] = num(p, "kParamAttack", 10) * .001f;
          f.p[12] = num(p, "kParamRelease", 100) * .001f;
          f.p[13] = serumThreshold(num(p, "kParamThresh", .25f));
          f.p[14] = std::max(1.f, num(p, "kParamRatio", 4));
          f.p[15] +=
              20 * std::log10(std::max(.000001f, num(p, "kParamMakeup", 1)));
        } else if (type == "FXDelay") {
          f.p[12] = num(p, "kParamTimeL", .25f);
          f.p[11] = num(p, "kParamTimeR", f.p[12]);
          f.p[2] = (str(p, "kParamMode").containsIgnoreCase("ping") ||
                    num(p, "kParamMode", 0) == 1)
                       ? 1
                       : 0;
          f.tempoSync = num(p, "kParamBeatSync", 1) > .5f;
          if (f.tempoSync) {
            auto beats = [](float raw) -> float {
              constexpr float bounds[] = {.007f, .014f,  .0295f, .065f,
                                          .11f,  .1795f, .27f,   .41f};
              for (int k = 0; k < 8; k++)
                if (raw < bounds[k])
                  return std::pow(2.f, k - 4);
              return 16.f;
            };
            f.p[12] = beats(f.p[12]) * num(p, "kParamOffsetL", 1);
            f.p[11] = beats(f.p[11]) * num(p, "kParamOffsetR", 1);
          } else {
            f.p[12] *= num(p, "kParamOffsetL", 1);
            f.p[11] *= num(p, "kParamOffsetR", 1);
          }
          if(num(p,"kParamLink",0)>.5f) f.p[11]=f.p[12];
        } else if (type == "FXReverb") {
          f.p[11] = num(p, "kParamSize", 50) * .01f;
          f.p[4] = num(p, "kParamFreqB", 50) * .01f;
          f.p[9] = num(p, "kParamWidth", 100) * .01f;
        } else if (type == "FXChorus" || type == "FXHyperD" ||
                   type == "FXFlanger") {
          f.p[11] = num(p, "kParamDepth", 4) * .001f;
          if (type == "FXHyperD")
            f.p[0] = std::max(f.p[0], num(p, "kParamDimEWet", 0) * .01f);
        } else if (type == "FXPhaser") {
        } else if (type == "FXConv") {
          String ref = str(kv.value, "relativePathToIR");
          f.impulse = sampleFromVar(get(kv.value, "embedded_audio"), ref,
                                    num(kv.value, "sampleRate", 44100));
          if (!f.impulse) {
            auto path = resolve(preset, root, ref, true);
            if (path != File())
              f.impulse = readAudioSample(path);
          }
          if (!f.impulse) {
            r.missing.addIfNotAlreadyThere("IMPULSE / " + ref);
            f.enabled = false;
          }
          f.p[1] = num(p, "kParamIpTrim", 0);
          f.p[11] = num(p, "kParamSize", 100) * .01f;
          f.p[12] = num(p, "kParamPredelay", 0);
          f.p[5] = num(p, "kParamAttack", 0);
          f.p[6] = num(p, "kParamDecay", 1000);
          r.notes.addIfNotAlreadyThere(
              "Convolucion: IR, tamano, pre-delay y envolvente; fase minima y "
              "tono no equivalentes a Serum.");
        } else if (type == "FXBode") {
          f.p[9] = num(p, "kParamFreq", num(p, "kParamShift", 1));
          r.notes.addIfNotAlreadyThere("Frequency shifter: aproximacion DSP, "
                                       "no equivalencia con Bode de Serum.");
        } else if (type == "FXUtils") {
          f.p[2] = 2;
          f.p[3] = num(p, "kParamHPF", 20);
          f.p[11] = num(p, "kParamWidth", 100) * .01f;
        } else {
          r.notes.add("Efecto no trasladado: " + type);
          continue;
        }
        hp.fx.push_back(f);
      }
    }
  }
}
} // namespace
std::shared_ptr<SampleData> readAudioSample(const File &file) {
  AudioFormatManager manager;
  manager.registerBasicFormats();
  std::unique_ptr<AudioFormatReader> reader(manager.createReaderFor(file));
  if (!reader || reader->numChannels < 1 || reader->numChannels > 2 ||
      reader->lengthInSamples < 1 || reader->lengthInSamples > 6000000)
    throw std::runtime_error(
        "Sample no admitido (max. 6 millones de muestras por canal)");
  AudioBuffer<float> b((int)reader->numChannels, (int)reader->lengthInSamples);
  if (!reader->read(&b, 0, b.getNumSamples(), 0, true, true))
    throw std::runtime_error("No se puede leer el sample");
  auto s = std::make_shared<SampleData>();
  s->name = file.getFileNameWithoutExtension().toStdString();
  s->rate = (float)reader->sampleRate;
  s->left.assign(b.getReadPointer(0), b.getReadPointer(0) + b.getNumSamples());
  if (b.getNumChannels() > 1)
    s->right.assign(b.getReadPointer(1),
                    b.getReadPointer(1) + b.getNumSamples());
  for (auto &ch : {&s->left, &s->right})
    for (float x : *ch)
      if (!std::isfinite(x) || std::abs(x) > 16)
        throw std::runtime_error("Sample invalido");
  return s;
}
std::shared_ptr<UserTable> spectralTable(const SampleData &sample) {
  constexpr int N = 2048;
  int frames = std::min(128, std::max(1, (int)sample.left.size() / 256));
  std::vector<float> result(frames * N);
  std::array<std::complex<float>, N> input{}, out{};
  float fundamental = 440 * std::pow(2.f, (sample.root - 69) / 12.f);
  for (int f = 0; f < frames; f++) {
    int start =
        frames == 1
            ? 0
            : (int)((sample.left.size() > N ? sample.left.size() - N : 0) *
                    (double)f / (frames - 1));
    for (int i = 0; i < N; i++)
      input[i] = {sample.read(start + i, 0) *
                      (.5f - .5f * std::cos(2 * pi * i / (N - 1))),
                  0};
    fft(input.data(), N);
    out.fill({0, 0});
    for (int h = 1; h < 512; h++) {
      int k = (int)std::round(fundamental * h * N / sample.rate);
      if (k >= N / 2)
        break;
      out[h] = input[k] * 2.f;
      out[N - h] = std::conj(out[h]);
    }
    fft(out.data(), N, true);
    for (int i = 0; i < N; i++)
      result[f * N + i] = clamp(out[i].real(), -8, 8);
  }
  return std::make_shared<UserTable>(sample.name + " / spectral", result, N);
}
void readHybridSerum2(const var &tree, const var &meta, ImportResult &r,
                      const File &file, const File &root) {
  r.format = 2;
  r.assets->name =
      str(meta, "presetName", file.getFileNameWithoutExtension()).toStdString();
  auto h = std::make_shared<HybridPatch>();
  h->sourceFormat = 2;
  r.values[HybridOn] = 1;
  auto global = pp(get(tree, "Global0"));
  h->bus1 = num(global, "kParamFXBus1Vol", 1);
  h->bus2 = num(global, "kParamFXBus2Vol", 1);
  h->s1Compatibility = num(global, "kParamS1Compatibility", 0) > .5f;
  put(r, ModWheel, num(global, "kParamModWheel", 0) * .01f);
  put(r, Output,
      -6 + 60 * std::log10(
                    std::max(.0001f, num(global, "kParamMasterVolume", .7f)) /
                    .7f));
  put(r, VoiceMode,
      num(global, "kParamMonoToggle", num(global, "kParamMono", 0)) > .5f
          ? (num(global, "kParamLegato", 0) > .5f ? 2 : 1)
          : 0);
  put(r, GlideTime, num(global, "kParamPortamentoTime", .001f));
  r.values[GlideOn] = num(global, "kParamPortamentoTime", 0) > .001f ? 1 : 0;
  put(r, FullBend,
      std::abs(num(global, "kParamBendRangeUp",
                   num(global, "kParamPitchBendUp", 2))));
  for (int i = 0; i < 8; i++) {
    auto m = get(tree, "Macro" + String(i));
    put(r, MacroBase + i, num(pp(m), "kParamValue", 0) * .01f);
    h->macroNames[i] = str(m, "name", "MACRO " + String(i + 1)).toStdString();
  }
  for (int i = 0; i < 5; i++) {
    int o = oscMap(i);
    auto mod = get(tree, "Oscillator" + String(i)), p = pp(mod);
    auto &os = h->osc[o];
    auto routing = pp(get(tree, "RoutingSlot" + String(i)));
    String route = str(routing, "kParamRoutingDest",
                       i == 0 ? "kRoutingDestFilter" : "kRoutingDestDirect");
    os.route = route.containsIgnoreCase("filter") ? 0 : route.containsIgnoreCase("none") ? 4 : route.containsIgnoreCase("master") ? 5 : 3;
    os.balance = num(routing, "kParamFilterBalance", 0) * .01f;
    os.send1 = num(routing, "kParamFXBus1Level", 0) * .01f;
    os.send2 = num(routing, "kParamFXBus2Level", 0) * .01f;
    bool enabled = num(p, "kParamEnable", i == 0 ? 1 : 0) > .5f;
    if (!enabled)
      continue;
    if (o == 4) {
      r.values[NoiseEnable] = 1;
      put(r, NoiseLevel, std::pow(num(p, "kParamVolume", .75f), 2));
      put(r, NoisePan, num(p, "kParamPan", 0) / 50);
      put(r, NoiseTune,
          num(p, "kParamOctave", 0) * 12 + num(p, "kParamPitch", 0));
      auto noise = get(mod, "NoiseOsc3"), np = pp(noise);
      String ref = str(noise, "relativePathToNoiseSample");
      os.sample = sampleFromVar(get(noise, "embeddedNoiseData"), ref,
                                num(noise, "sampleRate", 44100));
      if (!os.sample && ref.isNotEmpty()) {
        auto f = resolve(file, root, ref, true, true);
        if (f != File())
          os.sample = readAudioSample(f);
        else {
          r.missing.addIfNotAlreadyThere("NOISE / " + ref);
          r.values[NoiseEnable] = 0;
        }
      }
      os.keytrack =
          num(np, "kParamKeytrack", num(np, "kParamPitchTrack", 0)) > .5f;
      os.oneshot = num(np, "kParamOneShot", 0) > .5f;
      os.loop = !os.oneshot;
      if (os.sample)
        ++r.oscillators;
      continue;
    }
    int b = o * 8, q = OscExtraBase + o * 12;
    r.values[b + On] = 1;
    put(r, b + Level, std::pow(num(p, "kParamVolume", .75f), 2));
    put(r, b + Pan, num(p, "kParamPan", 0) / 50);
    float oct = num(p, "kParamOctave", 0);
    put(r, b + Octave, oct);
    put(r, Tune1 + o,
        (oct - r.values[b + Octave]) * 12 + num(p, "kParamPitch", 0) +
            num(p, "kParamFine", 0) * .01f);
    put(r, q, num(p, "kParamUnison", 1));
    put(r, b + Unison, std::min(4.f, num(p, "kParamUnison", 1)));
    put(r, q + 1, 200 * num(p, "kParamDetune", .2f));
    put(r, b + Detune, std::min(50.f, r.values[q + 1]));
    put(r, q + 4, num(p, "kParamDetuneWid", 100) * .01f);
    if (i == 4) {
      String kind = str(pp(get(mod, "SubOsc4")), "kParamShape", "kSine");
      std::vector<float> data(2048);
      for (int n = 0; n < 2048; n++) {
        float ph = n / 2048.f;
        data[n] = kind == "kSaw"        ? 2 * ph - 1
                  : kind == "kSquare"   ? (ph < .5f ? 1 : -1)
                  : kind == "kTriangle" ? 1 - 4 * std::abs(ph - .5f)
                                        : std::sin(2 * pi * ph);
      }
      r.assets->tables[o] =
          std::make_shared<UserTable>(kind.toStdString(), data, 2048);
      r.values[UseTable1 + o] = 1;
      r.values[q + 2] = 0;
      r.values[q + 3] = 0;
      ++r.oscillators;
      continue;
    }
    String kind = str(p, "kParamType", "kOsc_WT");
    int mode = kind == "kOsc_Sample"     ? 1
               : kind == "kOsc_Granular" ? 2
               : kind == "kOsc_Spectral" ? 3
                                         : 0;
    String module = mode == 1   ? "SampleOsc"
                    : mode == 2 ? "GranularOsc"
                    : mode == 3 ? "SpectralOsc"
                                : "WTOsc";
    if (kind.containsIgnoreCase("multi")) {
      readMultisample(get(mod, "MultiSampleOsc" + String(i)), os, r, file,
                      root);
      put(r, q + 10, 4);
      if (os.regions.empty())
        r.values[b + On] = 0;
      else
        ++r.oscillators;
      continue;
    }
    put(r, q + 10, (float)mode);
    auto detail = get(mod, module + String(i)), dp = pp(detail);
    put(r, q + 2, num(dp, "kParamInitialPhase", 180) / 360);
    put(r, q + 3, num(dp, "kParamRandomPhase", 100) * .01f);
    for (int w = 0; w < 2; w++) {
      String suf = w ? "2" : "", name = str(dp, "kParamWarpMenu" + suf, "kOff");
      int wm = warpMode(name);
      put(r, q + 5 + w * 2, (float)wm);
      float amt = num(dp, "kParamWarp" + suf, 0);
      put(r, q + 6 + w * 2, amt * .01f);
      if (wm)
        r.notes.addIfNotAlreadyThere("Warp " + name +
                                     ": algoritmo propio aproximado.");
      else if (name != "kOff" && name != "Off" && name != "kNone")
        r.notes.add("Warp no interpretado: " + name);
    }
    put(r, q + 9, num(dp, "kParamWarpSource", o == 0 ? 1 : 0));
    if (mode == 0) {
      String ref =
          str(detail, "relativePathToWT", "S2 Tables/Default Shapes.wav");
      auto data = floats(get(detail, "embeddedWTData"), 2048 * 256);
      std::shared_ptr<UserTable> table;
      if (!data.empty())
        table = std::make_shared<UserTable>(
            ref.isEmpty() ? "Embedded" : ref.toStdString(), data, 2048);
      else {
        auto f = resolve(file, root, ref);
        if (f != File())
          table = loadWavetable(f);
      }
      if (table) {
        r.assets->tables[o] = table;
        r.values[UseTable1 + o] = 1;
        float pos = num(dp, "kParamTablePos", 1);
        put(r, b + Position, (pos - 1) / std::max(1, table->frames - 1));
        ++r.oscillators;
      } else {
        r.missing.addIfNotAlreadyThere("TABLE / " + ref);
        r.values[b + On] = 0;
        r.notes.add("OSC " + String(o + 1) + ": falta la wavetable externa.");
      }
    } else {
      String ref = str(detail, "samplePathRelative");
      os.sample = sampleFromVar(get(detail, "embedded_audio"), ref,
                                num(detail, "sampleRate", 44100));
      if (!os.sample) {
        auto f = resolve(file, root, ref, true);
        if (f != File())
          os.sample = readAudioSample(f);
      }
      if (os.sample) {
        ++r.oscillators;
        String loop = str(p, "kParamLoopMode", "kForward");
        os.oneshot = loop.containsIgnoreCase("one");
        os.loop = !os.oneshot;
        os.sampleStart = clamp(num(p, "kParamStart", 0) * .01f, 0, 1);
        os.loopStart = clamp(num(p, "kParamLoopStart", 0) * .01f, 0, 1);
        os.loopEnd = clamp(num(p, "kParamLoopEnd", 100) * .01f, 0, 1);
        float scan = num(p, "kParamScanRate", 100) * .01f;
        if (loop.containsIgnoreCase("reverse"))
          scan = -std::abs(scan);
        put(r, q + 11, scan);
        os.grainSize = clamp(num(dp, "kParamGrainSize", .08f), .005f, 1);
        os.density = clamp(num(dp, "kParamDensity", 4), 1, 8);
        if (mode == 3) {
          os.spectral = spectralTable(*os.sample);
          r.notes.add("OSC " + String(o + 1) +
                      ": resintesis espectral armonica; transitorios "
                      "diferentes a Serum.");
        }
        if (mode == 2)
          r.notes.add(
              "OSC " + String(o + 1) +
              ": granular propio con ventana Hann; algoritmo aproximado.");
      } else {
        r.values[b + On] = 0;
        r.missing.addIfNotAlreadyThere("SAMPLE / " + ref);
      }
    }
  }
  for (int e = 0; e < 4; e++) {
    auto p = pp(get(tree, "Env" + String(e)));
    StringArray keys{"kParamAttack",  "kParamHold",    "kParamDecay",
                     "kParamSustain", "kParamRelease", "kParamCurve1",
                     "kParamCurve2",  "kParamCurve3"};
    float defs[] = {.005f, 0, 2, 1, .075f, 50, 66.6f, 66.6f};
    for (int k = 0; k < 8; k++)
      put(r, EnvExtraBase + e * 8 + k,
          num(p, keys[k], defs[k]) * (k >= 5 ? .01f : 1));
  }
  for (int e = 0; e < 2; e++) {
    int b = e ? FlightA : AmpA, q = EnvExtraBase + e * 8;
    put(r, b, r.values[q]);
    put(r, b + 1, r.values[q + 2]);
    put(r, b + 2, r.values[q + 3]);
    put(r, b + 3, r.values[q + 4]);
  }
  for (int l = 0; l < 10; l++) {
    auto m = get(tree, "LFO" + String(l)), p = pp(m),
         curve = get(m, "curveData");
    auto x = floats(get(curve, "xVals"), 1024),
         y = floats(get(curve, "yVals"), 1024),
         c = floats(get(curve, "curveVals"), 1024);
    h->lfo[l].x={0,.5f,1};h->lfo[l].y={1,0,0};h->lfo[l].power={.5f,.5f,.5f};
    if (x.size() >= 2 && x.size() == y.size()) {
      for (auto &v : y)
        v = 1 - clamp(v, 0, 1);
      for (size_t j = 1; j < x.size(); j++)
        if (x[j] < x[j - 1])
          throw std::runtime_error("LFO con puntos desordenados");
      h->lfo[l].x = x;
      h->lfo[l].y = y;
      h->lfo[l].power = c;
    }
    int q = LfoExtraBase + l * 4;
    put(r, q, num(p, "kParamRate", 1));
    put(r, q + 1, num(p, "kParamBeatSync", 1));
    String mode = str(p, "kParamMode", "Trigger");
    put(r, q + 2, mode == "Free" ? 0 : mode == "Envelope" ? 2 : 1);
    float index = std::round(
        14 * std::pow(std::max(0.f, num(p, "kParamRate", 6.25f)) / 100, .25f));
    float beats = std::pow(2.f, 7 - index);
    if (num(p, "kParamDotted", 0) > .5f)
      beats *= 1.5f;
    if (num(p, "kParamTriplets", 0) > .5f)
      beats *= 2.f / 3;
    put(r, q + 3, beats);
    h->lfoTiming[l]={std::fmod(std::max(0.f,num(p,"kParamPhase",0))/360.f,1.f),clamp(num(p,"kParamDelay",0),0,32),clamp(num(p,"kParamRise",0),0,32)};
    h->lfoHost[l]=num(p,"kParamAnchored",1)>.5f;
    if(num(p,"kParamSmooth",0)>0){h->lfoSmooth[l]=clamp(num(p,"kParamSmooth",0)*.001f,0,4);r.notes.addIfNotAlreadyThere("LFO Serum: suavizado unipolar aproximado; no calibrado contra el original.");}
  }
  for (int f = 0; f < 2; f++) {
    auto p = pp(get(tree, "VoiceFilter" + String(f)));
    int q = FilterExtraBase + f * 6;
    put(r, q, (float)filterType(str(p, "kParamType", "MgL12")));
    put(r, q + 1, 8 * std::pow(22050.f / 8, num(p, "kParamFreq", 1)));
    put(r, q + 2, num(p, "kParamReso", 10) * .01f);
    put(r, q + 3, num(p, "kParamDrive", 0) * .24f);
    put(r, q + 4,
        num(p, "kParamEnable", 0) > .5f ? num(p, "kParamWet", 100) * .01f : 0);
    put(r, q + 5, num(p, "kParamKeytrack", 0));
    h->filterGain[f] =
        std::pow(2 * clamp(num(p, "kParamLevelOut", .5f), 0, 1), 2);
    auto routing = pp(get(tree, "RoutingSlot" + String(f + 5)));
    h->filterSend1[f] = num(routing, "kParamFXBus1Level", 0) * .01f;
    h->filterSend2[f] = num(routing, "kParamFXBus2Level", 0) * .01f;
  }
  importClips(tree, r, *h);
  for (int i = 0; i < 64; i++) {
    auto p = pp(get(tree, "ModSlot" + String(i)));
    if (std::abs(num(p, "kParamCurveIn", 0)) > .001f ||
        num(p, "kParamMainCurveData", 0) > .5f ||
        num(p, "kParamDelayOffset", 0) > .001f)
      r.notes.add("ModSlot " + String(i) +
                  ": curva/retardo de ruta no trasladado.");
  }
  effects(r, tree, *h, file, root);
  routes(r, tree, *h);
  r.assets->hybrid = h;
  r.notes.add(String(h->routes.size()) + " rutas de modulacion cargadas; " +
              String(h->fx.size()) +
              " efectos en su orden original, distribuidos en tres buses.");
  r.notes.add("Motor autonomo: filtros, curvas, warp y FX aproximados. Sin "
              "comparacion A/B contra Serum no se afirma equivalencia sonora.");
  r.notes.add(
      "Granular/espectral: no todos los controles especializados del archivo "
      "se trasladan. SFZ parcial; splitters FX no implementados.");
  r.notes.add(
      "La posicion de wavetable se normaliza por el numero real de frames. Los "
      "presets recibidos; pendiente de contraste con Serum.");
  r.values[Chorus] = r.values[DelayMix] = r.values[ReverbMix] = 0;
}
namespace {
String pack(const std::vector<float> &v) {
  return MemoryBlock(v.data(), v.size() * 4).toBase64Encoding();
}
std::vector<float> unpack(const var &encoded, size_t limit) {
  String s = encoded.toString();
  if ((size_t)s.length() > limit * 6 + 64)
    throw std::runtime_error("Audio persistente demasiado grande");
  MemoryBlock b;
  if (!b.fromBase64Encoding(s) || b.getSize() % 4 || b.getSize() > limit * 4)
    throw std::runtime_error("Audio persistente invalido");
  std::vector<float> v(b.getSize() / 4);
  if (b.getSize())
    std::memcpy(v.data(), b.getData(), b.getSize());
  for (float x : v)
    if (!std::isfinite(x) || std::abs(x) > 16)
      throw std::runtime_error("Audio persistente no finito");
  return v;
}
var arr(const std::vector<float> &x) {
  Array<var> a;
  for (float f : x)
    a.add(f);
  return a;
}
} // namespace
namespace {
ValueTree saveRegion(const SampleRegion &r) {
  ValueTree n("REGION");
  n.setProperty("low", r.low, nullptr);
  n.setProperty("high", r.high, nullptr);
  n.setProperty("lv", r.lowVelocity, nullptr);
  n.setProperty("hv", r.highVelocity, nullptr);
  n.setProperty("root", r.root, nullptr);
  n.setProperty("gain", r.gain, nullptr);
  n.setProperty("tune", r.tune, nullptr);
  n.setProperty("pan", r.pan, nullptr);
  n.setProperty("offset", r.offset, nullptr);
  n.setProperty("end", r.end, nullptr);
  n.setProperty("ls", r.loopStart, nullptr);
  n.setProperty("le", r.loopEnd, nullptr);
  n.setProperty("loop", r.loop, nullptr);
  if (r.sample) {
    n.setProperty("name", String(r.sample->name), nullptr);
    n.setProperty("rate", r.sample->rate, nullptr);
    n.setProperty("left", pack(r.sample->left), nullptr);
    n.setProperty("right", pack(r.sample->right), nullptr);
  }
  return n;
}
SampleRegion loadRegion(const ValueTree &n) {
  SampleRegion r;
  auto a = std::make_shared<SampleData>();
  a->name = n.getProperty("name").toString().toStdString();
  a->rate = n.getProperty("rate", 44100);
  if (!std::isfinite(a->rate) || a->rate < 8000 || a->rate > 384000)
    throw std::runtime_error("SFZ sample rate invalido");
  a->left = unpack(n.getProperty("left"), 6000000);
  a->right = unpack(n.getProperty("right"), 6000000);
  if (a->left.empty() ||
      (!a->right.empty() && a->right.size() != a->left.size()))
    throw std::runtime_error("SFZ sample incompleto");
  r.sample = a;
  r.low = jlimit(0, 127, (int)n.getProperty("low", 0));
  r.high = jlimit(r.low, 127, (int)n.getProperty("high", 127));
  r.lowVelocity = jlimit(0, 127, (int)n.getProperty("lv", 0));
  r.highVelocity = jlimit(r.lowVelocity, 127, (int)n.getProperty("hv", 127));
  r.root = jlimit(0, 127, (int)n.getProperty("root", 60));
  auto val = [&](String key, float d, float lo, float hi) {
    float f = n.getProperty(key, d);
    if (!std::isfinite(f))
      throw std::runtime_error("SFZ parametro invalido");
    return clamp(f, lo, hi);
  };
  r.gain = val("gain", 1, 0, 16);
  r.tune = val("tune", 0, -108, 108);
  r.pan = val("pan", 0, -1, 1);
  r.offset = val("offset", 0, 0, (float)a->left.size() - 1);
  r.end = val("end", (float)a->left.size(), (float)r.offset + 1,
              (float)a->left.size());
  r.loopStart = val("ls", (float)r.offset, (float)r.offset, (float)r.end - 1);
  r.loopEnd = val("le", (float)r.end, (float)r.loopStart + 1, (float)r.end);
  r.loop = n.getProperty("loop", false);
  return r;
}
} // namespace
ValueTree saveHybrid(const HybridPatch &h) {
  ValueTree root("HYBRID");
  root.setProperty("s1", h.s1Compatibility, nullptr);
  root.setProperty("sourceFormat", h.sourceFormat, nullptr);
  for(int e=0;e<6;e++)root.setProperty("envDelay"+String(e),h.envDelay[e],nullptr);
  for(int e=0;e<2;e++)for(int k=0;k<8;k++)root.setProperty("extraEnv"+String(e)+"_"+String(k),h.extraEnv[e][k],nullptr);
  for(int l=0;l<10;l++)for(int k=0;k<3;k++)root.setProperty("lfoTiming"+String(l)+"_"+String(k),h.lfoTiming[l][k],nullptr);
  for(int l=0;l<10;l++){root.setProperty("lfoDirection"+String(l),h.lfoDirection[l],nullptr);root.setProperty("lfoSmooth"+String(l),h.lfoSmooth[l],nullptr);root.setProperty("lfoHost"+String(l),h.lfoHost[l],nullptr);}
  root.setProperty("info", String(h.sourceInfo), nullptr);
  root.setProperty("bus1", h.bus1, nullptr);
  root.setProperty("bus2", h.bus2, nullptr);
  for (int type = 0; type < 2; type++)
    for (int index = 0; index < 12; index++) {
      auto &c = type ? h.arps[index] : h.clips[index];
      ValueTree n("CLIP");
      n.setProperty("type", type, nullptr);
      n.setProperty("index", index, nullptr);
      n.setProperty("name", String(c.name), nullptr);
      n.setProperty("length", c.length, nullptr);
      n.setProperty("rate", c.rate, nullptr);
      n.setProperty("transpose", c.transpose, nullptr);
      n.setProperty("gate", c.gate, nullptr);
      n.setProperty("noteGate", c.noteGate, nullptr);
      for (auto &x : c.notes) {
        ValueTree note("NOTE");
        note.setProperty("at", x.at, nullptr);
        note.setProperty("duration", x.duration, nullptr);
        note.setProperty("velocity", x.velocity, nullptr);
        note.setProperty("chance", x.chance, nullptr);
        note.setProperty("note", x.note, nullptr);
        n.addChild(note, -1, nullptr);
      }
      root.addChild(n, -1, nullptr);
    }
  for (int i = 0; i < 8; i++)
    root.setProperty("macro" + String(i), String(h.macroNames[i]), nullptr);
  for (int o = 0; o < 5; o++) {
    auto &s = h.osc[o];
    ValueTree n("OSC");
    n.setProperty("index", o, nullptr);
    n.setProperty("route", s.route, nullptr);
    n.setProperty("balance", s.balance, nullptr);
    n.setProperty("send1", s.send1, nullptr);
    n.setProperty("send2", s.send2, nullptr);
    n.setProperty("loop", s.loop, nullptr);
    n.setProperty("keytrack", s.keytrack, nullptr);
    n.setProperty("oneshot", s.oneshot, nullptr);
    n.setProperty("start", s.sampleStart, nullptr);
    n.setProperty("loopStart", s.loopStart, nullptr);
    n.setProperty("loopEnd", s.loopEnd, nullptr);
    n.setProperty("grainSize", s.grainSize, nullptr);
    n.setProperty("density", s.density, nullptr);
    n.setProperty("jitter", s.jitter, nullptr);
    if (auto a = s.sample) {
      n.setProperty("name", String(a->name), nullptr);
      n.setProperty("rate", a->rate, nullptr);
      n.setProperty("root", a->root, nullptr);
      n.setProperty("left", pack(a->left), nullptr);
      n.setProperty("right", pack(a->right), nullptr);
      n.setProperty("spectral", s.spectral != nullptr, nullptr);
    }
    for (auto &region : s.regions)
      n.addChild(saveRegion(region), -1, nullptr);
    root.addChild(n, -1, nullptr);
  }
  for (int l = 0; l < 10; l++) {
    ValueTree n("LFO");
    n.setProperty("index", l, nullptr);
    n.setProperty("x", JSON::toString(arr(h.lfo[l].x)), nullptr);
    n.setProperty("y", JSON::toString(arr(h.lfo[l].y)), nullptr);
    n.setProperty("power", JSON::toString(arr(h.lfo[l].power)), nullptr);
    root.addChild(n, -1, nullptr);
  }
  for (auto &m : h.routes) {
    ValueTree n("MOD");
    n.setProperty("source", m.source, nullptr);
    n.setProperty("aux", m.aux, nullptr);
    n.setProperty("dest", m.dest, nullptr);
    n.setProperty("amount", m.amount, nullptr);
    n.setProperty("scale", m.scale, nullptr);
    n.setProperty("bipolar", m.bipolar, nullptr);
    n.setProperty("label", String(m.label), nullptr);
    root.addChild(n, -1, nullptr);
  }
  for (auto &f : h.fx) {
    ValueTree n("FX");
    n.setProperty("type", String(f.type), nullptr);
    n.setProperty("name", String(f.name), nullptr);
    n.setProperty("bus", f.bus, nullptr);
    n.setProperty("instance", f.instance, nullptr);
    n.setProperty("enabled", f.enabled, nullptr);
    n.setProperty("serumMix", f.serumMix, nullptr);
    n.setProperty("outputKnob", f.outputKnob, nullptr);
    n.setProperty("tempoSync", f.tempoSync, nullptr);
    n.setProperty("auxSync",f.auxSync,nullptr);
    n.setProperty("equalPowerMix",f.equalPowerMix,nullptr);
    n.setProperty("logFreq",f.logarithmicFrequencyMod,nullptr);
    for (int i = 0; i < 16; i++)
      n.setProperty("p" + String(i), f.p[i], nullptr);
    if (f.impulse) {
      SampleRegion ir;
      ir.sample = f.impulse;
      ir.end = f.impulse->left.size();
      n.addChild(saveRegion(ir), -1, nullptr);
    }
    root.addChild(n, -1, nullptr);
  }
  for (int i = 0; i < 2; i++) {
    root.setProperty("fg_" + String(i), h.filterGain[i], nullptr);
    root.setProperty("fs1_" + String(i), h.filterSend1[i], nullptr);
    root.setProperty("fs2_" + String(i), h.filterSend2[i], nullptr);
  }
  return root;
}
std::shared_ptr<HybridPatch> restoreHybrid(const ValueTree &root) {
  if (!root.isValid())
    return {};
  if (root.getNumChildren() > 160)
    throw std::runtime_error("Estado ampliado demasiado complejo");
  auto h = std::make_shared<HybridPatch>();
  h->s1Compatibility = root.getProperty("s1", false);
  h->sourceFormat = jlimit(0, 3, (int)root.getProperty("sourceFormat", 0));
  h->sourceInfo = root.getProperty("info").toString().toStdString();
  h->bus1 = clamp((float)root.getProperty("bus1", 1), 0, 2);
  h->bus2 = clamp((float)root.getProperty("bus2", 1), 0, 2);
  for (int i = 0; i < 8; i++)
    h->macroNames[i] =
        root.getProperty("macro" + String(i)).toString().toStdString();
  auto val = [](const ValueTree &n, const String &k, float d) {
    float f = n.getProperty(k, d);
    if (!std::isfinite(f))
      throw std::runtime_error("Parametro ampliado no finito");
    return f;
  };
  for(int e=0;e<6;e++)h->envDelay[e]=clamp(val(root,"envDelay"+String(e),0),0,32);
  for(int e=0;e<2;e++)for(int k=0;k<8;k++)h->extraEnv[e][k]=clamp(val(root,"extraEnv"+String(e)+"_"+String(k),h->extraEnv[e][k]),0,k<5?32.f:1.f);
  for(int l=0;l<10;l++)for(int k=0;k<3;k++)h->lfoTiming[l][k]=clamp(val(root,"lfoTiming"+String(l)+"_"+String(k),0),0,k?32.f:1.f);
  for(int l=0;l<10;l++){h->lfoDirection[l]=(int)clamp(val(root,"lfoDirection"+String(l),0),0,2);h->lfoSmooth[l]=clamp(val(root,"lfoSmooth"+String(l),0),0,4);h->lfoHost[l]=(bool)root.getProperty("lfoHost"+String(l),false);}

  for (auto n : root) {
    if (n.hasType("OSC")) {
      int o = n.getProperty("index", -1);
      if (o < 0 || o > 4)
        throw std::runtime_error("OSC invalido");
      auto &s = h->osc[o];
      s.route = jlimit(0, 5, (int)n.getProperty("route", 0));
      s.balance = clamp(val(n, "balance", 0), 0, 1);
      s.send1 = clamp(val(n, "send1", 0), 0, 1);
      s.send2 = clamp(val(n, "send2", 0), 0, 1);
      s.loop = n.getProperty("loop", true);
      s.keytrack = n.getProperty("keytrack", true);
      s.oneshot = n.getProperty("oneshot", false);
      s.sampleStart = clamp(val(n, "start", 0), 0, 1);
      s.loopStart = clamp(val(n, "loopStart", 0), 0, 1);
      s.loopEnd = clamp(val(n, "loopEnd", 1), 0, 1);
      s.grainSize = clamp(val(n, "grainSize", .08f), .005f, 1);
      s.density = clamp(val(n, "density", 4), 1, 8);
      s.jitter = clamp(val(n, "jitter", .1f), 0, 1);
      if (n.hasProperty("left")) {
        auto a = std::make_shared<SampleData>();
        a->name = n.getProperty("name").toString().toStdString();
        a->rate = val(n, "rate", 44100);
        if (a->rate < 8000 || a->rate > 384000)
          throw std::runtime_error("Sample rate invalido");
        a->root = jlimit(0, 127, (int)n.getProperty("root", 60));
        a->left = unpack(n.getProperty("left"), 6000000);
        a->right = unpack(n.getProperty("right"), 6000000);
        if (a->left.empty() ||
            !a->right.empty() && a->right.size() != a->left.size())
          throw std::runtime_error("Sample incompleto");
        s.sample = a;
        if ((bool)n.getProperty("spectral", false))
          s.spectral = spectralTable(*a);
      }
      if (n.getNumChildren() > 128)
        throw std::runtime_error("Demasiadas regiones SFZ");
      for (auto child : n)
        if (child.hasType("REGION"))
          s.regions.push_back(loadRegion(child));
    } else if (n.hasType("LFO")) {
      int l = n.getProperty("index", -1);
      if (l < 0 || l > 9)
        throw std::runtime_error("LFO invalido");
      auto &c = h->lfo[l];
      c.x = floats(JSON::parse(n.getProperty("x").toString()), 1024);
      c.y = floats(JSON::parse(n.getProperty("y").toString()), 1024);
      c.power = floats(JSON::parse(n.getProperty("power").toString()), 1024);
      if (c.x.size() < 2 || c.x.size() != c.y.size() ||
          !std::is_sorted(c.x.begin(), c.x.end()))
        throw std::runtime_error("Curva LFO invalida");
    } else if (n.hasType("CLIP")) {
      int index = n.getProperty("index", -1), type = n.getProperty("type", -1);
      if (index < 0 || index > 11 || type < 0 || type > 1 ||
          n.getNumChildren() > 8192)
        throw std::runtime_error("Clip persistente invalido");
      auto &c = type ? h->arps[index] : h->clips[index];
      c.name = n.getProperty("name").toString().toStdString();
      c.length = clamp(val(n, "length", 4), .015625f, 1024);
      c.rate = clamp(val(n, "rate", 1), .0625f, 4);
      c.transpose = clamp(val(n, "transpose", 0), -48, 48);
      c.gate = clamp(val(n, "gate", 1), .01f, 4);
      c.noteGate = n.getProperty("noteGate", true);
      for (auto note : n) {
        ClipNote x;
        x.at = clamp(val(note, "at", 0), 0, 1024);
        x.duration = clamp(val(note, "duration", .25f), .001f, 1024);
        x.velocity = clamp(val(note, "velocity", .8f), 0, 1);
        x.chance = clamp(val(note, "chance", 1), 0, 1);
        x.note = jlimit(type ? -128 : 0, 127,
                        (int)note.getProperty("note", type ? 0 : 60));
        c.notes.push_back(x);
      }
      std::stable_sort(c.notes.begin(), c.notes.end(),
                       [](auto &a, auto &b) { return a.at < b.at; });
    } else if (n.hasType("MOD")) {
      if (h->routes.size() >= 64)
        throw std::runtime_error("Demasiadas rutas");
      ModRoute m;
      m.source = jlimit(0, 61, (int)n.getProperty("source", 0));
      m.aux = jlimit(0, 61, (int)n.getProperty("aux", 0));
      m.dest = jlimit(-1, HMCount - 1, (int)n.getProperty("dest", -1));
      m.amount = clamp(val(n, "amount", 0), -1, 1);
      m.scale = clamp(val(n, "scale", 1), -10000, 10000);
      m.bipolar = n.getProperty("bipolar", false);
      m.label = n.getProperty("label").toString().toStdString();
      h->routes.push_back(m);
    } else if (n.hasType("FX")) {
      if (h->fx.size() >= 48)
        throw std::runtime_error("Demasiados efectos");
      FxSpec f;
      f.type = n.getProperty("type").toString().toStdString();
      f.name = n.getProperty("name").toString().toStdString();
      f.bus = jlimit(0, 2, (int)n.getProperty("bus", 0));
      f.instance = jlimit(0, 247, (int)n.getProperty("instance", 0));
      f.enabled = n.getProperty("enabled", true);
      f.serumMix = n.getProperty("serumMix", false);
      f.outputKnob = clamp(val(n, "outputKnob", -1), -1, 1);
      f.tempoSync = n.getProperty("tempoSync", false);
      f.auxSync=jlimit(-1,1,(int)n.getProperty("auxSync",-1));
      f.equalPowerMix=n.getProperty("equalPowerMix",false);
      f.logarithmicFrequencyMod=n.getProperty("logFreq",false);
      for (int i = 0; i < 16; i++)
        f.p[i] = val(n, "p" + String(i), 0);
      if (n.getChildWithName("REGION").isValid())
        f.impulse = loadRegion(n.getChildWithName("REGION")).sample;
      h->fx.push_back(f);
    }
  }
  for (int i = 0; i < 2; i++) {
    h->filterGain[i] = clamp(val(root, "fg_" + String(i), 1), 0, 4);
    h->filterSend1[i] = clamp(val(root, "fs1_" + String(i), 0), 0, 1);
    h->filterSend2[i] = clamp(val(root, "fs2_" + String(i), 0), 0, 1);
  }
  return h;
}
void upgradeHybridSerum1(const unsigned char *b, size_t n, ImportResult &r,
                         const File &preset, const File &root) {
  auto h = std::make_shared<HybridPatch>();
  h->s1Compatibility = true;
  r.values[HybridOn] = 1;
  auto raw = [&](size_t off, float fallback = 0.f) {
    float f = fallback;
    if (off + 4 <= n)
      std::memcpy(&f, b + off, 4);
    return std::isfinite(f) ? f : fallback;
  };
  auto par = [&](int id, float fallback = 0.f) {
    return clamp(
        raw(id < 228 ? 0x3460 + 4 * id : 0x4ae0 + 4 * (id - 228), fallback), 0,
        1);
  };
  auto text = [&](size_t off) {
    if (off >= n)
      return String();
    size_t count = 0;
    while (count < 512 && off + count < n && b[off + count])
      count++;
    return String::fromUTF8((const char *)b + off, (int)count);
  };
  for (int i = r.notes.size() - 1; i >= 0; i--)
    if (r.notes[i].contains("rutas de modulacion") ||
        r.notes[i].contains("mono/legato") ||
        r.notes[i].contains("warp/FM/AM") ||
        r.notes[i].contains("etapa HOLD") || r.notes[i].contains("Unison"))
      r.notes.remove(i);
  for (int o = 0; o < 4; o++) {
    int q = OscExtraBase + o * 12, old = o * 8;
    put(r, q, r.values[old + Unison]);
    put(r, q + 1, r.values[old + Detune]);
    if (o < 2) {
      put(r, q, std::max(1.f, std::round(par(o * 13 + 6) * 16)));
      put(r, q + 1, 200 * std::pow(par(o * 13 + 7), 2));
      put(r, q + 2, par(o * 13 + 13));
      put(r, q + 3, par(o * 13 + 12));
      int wm = (int)std::round(par(168 + o) * 23);
      int map[] = {0,  1,  1, 1, 2, 3, 4, 5, 11, 11, 11, 12,
                   12, 13, 7, 8, 9, 7, 7, 7, 7,  7,  7,  7};
      put(r, q + 5, map[jlimit(0, 23, wm)]);
      put(r, q + 6, par(o * 13 + 9));
      put(r, q + 9, o == 0 ? 1 : 0);
    } else if (o == 3) {
      put(r, q + 2, 0);
      put(r, q + 3, 0);
    }
    h->osc[o].route = 3;
  }
  for (int i = 0; i < 4; i++)
    h->osc[i == 2 ? 4 : i == 3 ? 3 : i].route = par(40 + i) > .5f ? 1 : 3;
  for (int e = 0; e < 3; e++) {
    int src = e == 0 ? 35 : e == 1 ? 51 : 56, q = EnvExtraBase + e * 8;
    put(r, q, 32 * std::pow(par(src), 5));
    put(r, q + 1, 32 * std::pow(par(src + 1), 5));
    put(r, q + 2, 32 * std::pow(par(src + 2), 5));
    put(r, q + 3, e == 0 ? par(src + 3) * par(src + 3) : par(src + 3));
    put(r, q + 4, 32 * std::pow(par(src + 4), 5));
    for (int k = 0; k < 3; k++)
      put(r, q + 5 + k, par(71 + e * 3 + k, .5f));
  }
  put(r, FilterExtraBase, 1);
  put(r, FilterExtraBase + 1, r.values[Cutoff]);
  put(r, FilterExtraBase + 2, r.values[Resonance]);
  put(r, FilterExtraBase + 3, r.values[Drive]);
  put(r, FilterExtraBase + 4, par(216) > .5f ? par(49) : 0);
  put(r, FullBend, r.values[BendRange]);
  put(r, ModWheel, par(217));
  for (int i = 0; i < 4; i++) {
    put(r, MacroBase + i, par(218 + i));
    h->macroNames[i] = "MACRO " + std::to_string(i + 1);
  }
  size_t flags = 0;
  for (size_t off : {size_t(0x4c48), size_t(0x4c44), size_t(0x4b9c)})
    if (off + 0x64 <= n && std::abs(raw(off) - .5f) < .001f &&
        std::abs(raw(off + 0x30) - 1) < .001f) {
      flags = off;
      put(r, VoiceMode,
          raw(off + 0x10) > .5f ? (raw(off + 0x14) > .5f ? 2 : 1) : 0);
      break;
    }
  if (r.values[VoiceMode] > .5f)
    r.notes.add("Modo mono/legato conservado en el motor ampliado.");
  if (par(214) > .5f) {
    auto ref = text(0x4008);
    auto f = resolve(preset, root, ref, true, true);
    if (f != File()) {
      h->osc[4].sample = readAudioSample(f);
      h->osc[4].keytrack = flags && raw(flags + 0x28) > .5f;
      h->osc[4].oneshot = flags && raw(flags + 0x24) > .5f;
      h->osc[4].loop = !h->osc[4].oneshot;
      r.values[NoiseEnable] = 1;
      r.values[NoiseLevel] = par(27) * par(27);
      r.values[NoisePan] = par(30) * 2 - 1;
      ++r.oscillators;
    } else
      r.missing.addIfNotAlreadyThere("NOISE / " + ref);
  }
  auto readDouble = [&](size_t off) {
    double x = 0;
    if (off + 8 <= n)
      std::memcpy(&x, b + off, 8);
    return std::isfinite(x) ? (float)x : 0.f;
  };
  bool modern = n >= 0x84d8 + 8 * 0x2d28;
  for (int l = 0; l < 8; l++) {
    size_t base = modern ? 0x84d8 + l * 0x2d28 : (l < 4 ? 0x280 : 0x1b70);
    int limit = modern ? 480 : 65;
    auto &curve = h->lfo[l];
    curve.x.clear();
    curve.y.clear();
    curve.power.clear();
    for (int i = 0; i < limit; i++) {
      size_t xoff = modern ? base + 0xf08 + i * 8
                           : base + (4 + l % 4) * 520 + i * 8,
             yoff = modern ? base + 0x1e08 + i * 8
                           : base + (8 + l % 4) * 520 + i * 8,
             coff = modern ? base + 8 + i * 8 : base + (l % 4) * 520 + i * 8;
      float x = clamp(readDouble(xoff), 0, 1);
      if (!curve.x.empty() && x < curve.x.back())
        break;
      curve.x.push_back(x);
      curve.y.push_back(1 - clamp(readDouble(yoff), 0, 1));
      curve.power.push_back(clamp(readDouble(coff), 0, 1));
      if (x >= 1)
        break;
    }
    if (curve.x.size() < 2 || curve.x.back() < .9f)
      curve = Curve{};
    size_t record = modern ? base + 0x2d08 : (l < 4 ? 0x1ae0 : 0x6db8);
    auto flag = [&](int which) {
      size_t off = modern ? record + which : record + 0x14 + which * 4 + l % 4;
      return off < n ? b[off] != 0 : false;
    };
    int q = LfoExtraBase + l * 4;
    float rate = par(l < 4 ? 61 + l : 260 + l - 4, .5f);
    put(r, q, 100 * std::pow(rate, 4));
    put(r, q + 1, flag(1) ? 0 : 1);
    put(r, q + 2, flag(4) ? (flag(5) ? 2 : 1) : 0);
    float index = std::round(14 * rate);
    float beats = std::pow(2.f, 7 - index);
    if (flag(2))
      beats *= 1.5f;
    if (flag(3))
      beats *= 2.f / 3;
    put(r, q + 3, beats);
  }
  auto source = [](int id) {
    if (id == 0 || id <= 4)
      return id;
    if (id <= 12)
      return id + 1;
    if (id == 13)
      return 16;
    if (id == 14)
      return 17;
    if (id == 15)
      return 18;
    if (id == 16)
      return 19;
    if (id == 17 || id == 18)
      return 21 + id - 17;
    if (id == 19)
      return 20;
    if (id >= 20 && id <= 23)
      return id + 1;
    if (id >= 24 && id <= 27)
      return id + 1;
    if (id == 28)
      return 33;
    if (id >= 29 && id <= 31)
      return id + 5;
    if (id == 32)
      return 37;
    if (id == 33)
      return 38;
    return 0;
  };
  for (size_t off = 0; off + 40 <= n; off++)
    if (b[off + 32] == 0x80 && b[off + 33] == 0x80 && b[off + 35] == 0xff &&
        b[off + 34] < 32) {
      int src = b[off + 20] | b[off + 21] << 8,
          dst = b[off + 26] | b[off + 27] << 8;
      if (!src) {
        off += 39;
        continue;
      }
      ModRoute m;
      m.source = source(src);
      m.aux = source(b[off + 22] | b[off + 23] << 8);
      m.amount = clamp(raw(off + 4), -1, 1) * clamp(raw(off + 8, 1), 0, 1);
      m.bipolar = b[off + 12] != 0;
      m.label = "S1 parameter " + std::to_string(dst);
      for (int o = 0; o < 2; o++) {
        int p = o * 13, d = o * 12;
        if (dst == p + 1)
          m.dest = d;
        if (dst == p + 2)
          m.dest = d + 1;
        if (dst == p + 4) {
          m.dest = d + 2;
          m.scale = 24;
        }
        if (dst == p + 5) {
          m.dest = d + 2;
          m.scale = 2;
        }
        if (dst == p + 10) {
          m.dest = d + 2;
          m.scale = 128;
        }
        if (dst == p + 7)
          m.dest = d + 4;
        if (dst == p + 9)
          m.dest = d + 6;
        if (dst == p + 11)
          m.dest = d + 3;
      }
      if (dst == 45)
        m.dest = HMFilter + 1;
      if (dst == 46)
        m.dest = HMFilter + 2;
      if (dst == 47)
        m.dest = HMFilter + 3;
      if (dst == 49)
        m.dest = HMFilter + 4;
      for (int e = 0; e < 3; e++) {
        int src = e == 0 ? 35 : e == 1 ? 51 : 56;
        if (dst >= src && dst <= src + 4)
          m.dest = HMEnv + e * 8 + (dst - src);
      }
      if (dst >= 61 && dst <= 64) {
        m.dest = HMLfo + dst - 61;
        m.scale = 8;
      }
      if (dst == 222)
        m.dest = HMGlobal;
      if (dst == 80) {
        m.dest = HMGlobal + 1;
        m.scale = 128;
      }
      if (m.dest >= 0 && m.source > 0 && h->routes.size() < 64)
        h->routes.push_back(m);
      else
        r.notes.add("S1: ruta no trasladada al parametro " + String(dst));
      off += 39;
    }
  if (r.values[Chorus] > 0) {
    FxSpec f;
    f.type = "FXChorus";
    f.p[0] = r.values[Chorus];
    f.p[9] = .22f;
    f.p[11] = .004f;
    h->fx.push_back(f);
  }
  if (r.values[DelayMix] > 0) {
    FxSpec f;
    f.type = "FXDelay";
    f.p[0] = r.values[DelayMix];
    f.p[10] = r.values[DelayFeedback];
    f.p[11] = f.p[12] = .25f;
    f.p[2] = 1;
    h->fx.push_back(f);
  }
  if (r.values[ReverbMix] > 0) {
    FxSpec f;
    f.type = "FXReverb";
    f.p[0] = r.values[ReverbMix];
    f.p[11] = r.values[ReverbSize];
    f.p[9] = 1;
    f.p[4] = .5f;
    h->fx.push_back(f);
  }
  // Existing WAVE effect controls retain their values; avoid applying duplicate
  // racks.
  h->fx.clear();
  r.assets->hybrid = h;
  r.notes.add(String(h->routes.size()) +
              " rutas S1 cargadas, 8 curvas LFO y 3 envolventes. "
              "Filtros/warp/FX aproximados.");
}
wave::Curve readXferShape(const File &file) {
  MemoryBlock bytes;
  if (file.getSize() > 2 * 1024 * 1024 || !file.loadFileAsData(bytes))
    throw std::runtime_error("Forma LFO no disponible");
  var meta;
  auto tree = wave::decodeXferContainer(bytes, meta, "XferShape"),
       data = get(tree, "LFO");
  wave::Curve curve;
  curve.x = floats(get(data, "xVals"), 1024);
  curve.y = floats(get(data, "yVals"), 1024);
  curve.power = floats(get(data, "curveVals"), 1024);
  if (curve.x.size() < 2 || curve.x.size() != curve.y.size() ||
      !std::is_sorted(curve.x.begin(), curve.x.end()))
    throw std::runtime_error("Forma LFO invalida");
  for (float &x : curve.x)
    x = clamp(x, 0, 1);
  for (float &y : curve.y)
    y = 1 - clamp(y, 0, 1);
  return curve;
}
std::vector<wave::FxSpec> readXferEffects(const File &file, const File &root,
                                          String &report) {
  MemoryBlock bytes;
  if (file.getSize() > 64 * 1024 * 1024 || !file.loadFileAsData(bytes))
    throw std::runtime_error("Preset FX no disponible");
  var meta;
  bool rack = file.hasFileExtension("SerumFXRack");
  auto data =
      wave::decodeXferContainer(bytes, meta, rack ? "SerumFXRack" : "SerumFX");
  var tree(new DynamicObject);
  if (rack)
    tree.getDynamicObject()->setProperty("FXRack0", get(data, "FXRack"));
  else {
    Array<var> list;
    list.add(data);
    var rackData(new DynamicObject);
    rackData.getDynamicObject()->setProperty("FX", var(list));
    tree.getDynamicObject()->setProperty("FXRack0", rackData);
  }
  wave::ImportResult result;
  wave::HybridPatch patch;
  effects(result, tree, patch, file, root);
  report = "FX importados: " + String((int)patch.fx.size()) +
           ". Algoritmos propios aproximados.\n" +
           result.notes.joinIntoString("\n") + "\n" +
           result.missing.joinIntoString("\n");
  if (patch.fx.empty() && !rack)
    throw std::runtime_error("El archivo no contiene efectos compatibles");
  return patch.fx;
}

std::vector<wave::NoteClip> readXferClips(const File &file, bool &arp,
                                          String &report) {
  MemoryBlock bytes;
  if (file.getSize() > 8 * 1024 * 1024 || !file.loadFileAsData(bytes))
    throw std::runtime_error("Patron no disponible");
  var meta;
  auto tree = wave::decodeXferContainer(bytes, meta,
                                        file.getFileExtension().substring(1));
  arp = file.hasFileExtension("XferArp;XferArpBank");
  bool bank = file.hasFileExtension("XferClipBank;XferArpBank");
  std::vector<wave::NoteClip> clips;
  int notes = 0;
  for (int i = 0; i < (bank ? 12 : 1); i++) {
    auto c = readClip(get(tree, String(arp ? "ArpClip" : "MidiClip") +
                                    (bank ? String(i) : String())),
                      arp);
    notes += (int)c.notes.size();
    clips.push_back(std::move(c));
  }
  report = String((int)clips.size()) + " slots, " + String(notes) +
           " notas. Tiempos, duraciones, velocidad y probabilidad.\nSin "
           "expresion, strum, ratchets, escalas, launch quantize ni algoritmos "
           "ARP sin notas explicitas.";
  return clips;
}
