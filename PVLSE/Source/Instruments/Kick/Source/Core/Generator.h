#pragma once
#include "Parameters.h"
#include "FittedPresets.h"
#include <map>
#include <random>
#include <regex>
#include <set>
namespace peerk
{
using Values = std::map<std::string, float>;
inline Values defaults()
{
    Values v;
    for (auto &p : parameterList())
        v[p.id] = p.def;
    return v;
}
inline Settings settingsOf(const Values &v)
{
    return Settings::read([&](const std::string &id) { return v.at(id); });
}
inline const std::array<const char*,20> styles={"Peerk Kicks 01","Peerk Kicks 02","Peerk Kicks 03","Peerk Kicks 04","Peerk Kicks 05","Peerk Kicks 06","Peerk Kicks 07","Peerk Kicks 08","Peerk Kicks 09","Peerk Kicks 10","Peerk Kicks 11","Peerk Kicks 12","Peerk Kicks 13","Peerk Kicks 14","Peerk Kicks 15","Peerk Kicks 16","Peerk Kicks 17","Peerk Kicks 18","Peerk Kicks 19","Peerk Kicks 20"};
inline Values generate(int index,uint32_t seed){(void)seed;index=std::clamp(index,0,19);Values v=defaults();auto params=parameterList();for(size_t i=0;i<std::size(fittedPresets[0]);++i)v[params[i].id]=fittedPresets[index][i];v["l4gain"]=0;return v;}
inline Values mutate(Values v, uint32_t seed, const std::set<std::string> &locked,
                     double amount = .12)
{
    std::mt19937 rng(seed);
    for (auto &p : parameterList())
        if (!locked.count(p.id) && !p.integral && p.id.find("Count") == std::string::npos)
        {
            if (p.id.find("amp") == 0 || p.id.find("pitch0") == 0 || p.id.find("pitch1") == 0 ||
                p.id.find("pitch2") == 0 || p.id.find("pitch3") == 0)
                continue;
            float delta = std::uniform_real_distribution<float>(-1, 1)(rng) * float(amount) *
                          std::min(p.hi - p.lo, std::max(.1f, std::abs(v[p.id])));
            v[p.id] = std::clamp(v[p.id] + delta, p.lo, p.hi);
        }
    return v;
}
inline Values interpret(std::string text, Values v)
{
    for (auto &c : text)
        c = char(std::tolower(static_cast<unsigned char>(c)));
    auto has = [&](const char *t) { return text.find(t) != std::string::npos; };
    for (int i = 0; i < 20; ++i)
    {
        std::string name = styles[i];
        for (auto &c : name)
            c = char(std::tolower(c));
        if (text.find(name) != std::string::npos)
        {
            v = generate(i, 140);
            break;
        }
    }
    std::smatch match;
    if (std::regex_search(text, match, std::regex("([0-9]{2,3})\\s*bpm")))
        v["bpm"] = float(clamp(std::stod(match[1]), 60, 200));
    if (has("profundo") || has("deep"))
    {
        v["tune"] = 42;
        v["sub"] = .85;
    }
    if (has("seco") || has("dry"))
    {
        v["transient"] = .75;
        v["pitchTime"] = 20;
        v["rumble"] = 0;
    }
    if (has("corta") || has("short"))
        v["decay"] = 250;
    if (has("larga") || has("long"))
        v["decay"] = 900;
    if (has("analog"))
    {
        v["algorithm"] = 2;
        v["drive"] = 9;
        v["driveMix"] = .4;
    }
    if (has("rumble"))
        v["rumble"] = .6;
    return v;
}
} // namespace peerk
