/*
 * Local (mod-bot-tactics BG bench, ".bench bg ... sideA=k=v,k=v sideB=..."): per-bot overrides of battleground
 * logic switches, so an A/B test can turn a switch on for one side only.
 *
 * Use in BG code (any thread, no cost while no bench runs - one relaxed atomic load):
 *
 *     #include "BgSideConf.h"
 *     bool on = BgSideConf::GetBool(bot->GetGUID(), "bg.some_switch", sPlayerbotAIConfig.someSwitch);
 *     int  n  = BgSideConf::GetInt(bot->GetGUID(), "bg.some_number", cfgDefault);
 *
 * The key is any string (case-insensitive; use the conf key or a short name). A bot with no override for the key,
 * and every bot outside a bench run, get the default you pass. The bench (BgBench.cpp) maps a bot to side A / B per
 * match (SetBotSide) and holds the "k=v" items of each side (SetItems). Header-only; state lives in function-local
 * statics (one copy per binary).
 */
#ifndef BG_SIDE_CONF_H
#define BG_SIDE_CONF_H

#include "ObjectGuid.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdlib>
#include <map>
#include <mutex>
#include <string>
#include <unordered_map>

namespace BgSideConf
{
    struct State
    {
        std::mutex m;
        std::unordered_map<uint64, int> side;          // bot raw guid -> side 0 / 1
        std::unordered_map<std::string, double> conf[2];
        std::map<std::string, uint32> hits;            // key -> times an overridden bot asked for it (typo check)
        std::atomic<bool> any{false};
    };

    inline State& S()
    {
        static State s;
        return s;
    }

    inline std::string Lower(std::string s)
    {
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return std::tolower(c); });
        return s;
    }

    // "key=value,key2:value2" (value a number or on/off/true/false) into side 0 / 1. Returns "" or an error text.
    inline std::string SetItems(int side, std::string const& items)
    {
        State& st = S();
        std::lock_guard<std::mutex> lock(st.m);
        st.conf[side & 1].clear();
        size_t pos = 0;
        while (pos <= items.size() && !items.empty())
        {
            size_t end = items.find(',', pos);
            std::string it = items.substr(pos, end == std::string::npos ? std::string::npos : end - pos);
            pos = end == std::string::npos ? items.size() + 1 : end + 1;
            if (it.empty())
                continue;
            size_t eq = it.find_first_of("=:");
            if (eq == std::string::npos || eq == 0 || eq + 1 >= it.size())
                return " bad item '" + it + "' (want key=value)";
            std::string key = Lower(it.substr(0, eq));
            std::string v = Lower(it.substr(eq + 1));
            double d = 0.0;
            if (v == "on" || v == "true" || v == "yes")
                d = 1.0;
            else if (v == "off" || v == "false" || v == "no")
                d = 0.0;
            else
            {
                char* endp = nullptr;
                d = std::strtod(v.c_str(), &endp);
                if (endp == v.c_str() || *endp)
                    return " bad value in '" + it + "'";
            }
            st.conf[side & 1][key] = d;
        }
        return "";
    }

    // Bot -> side for the current match (-1 = no override, bot released).
    inline void SetBotSide(ObjectGuid guid, int side)
    {
        State& st = S();
        std::lock_guard<std::mutex> lock(st.m);
        if (side < 0)
            st.side.erase(guid.GetRawValue());
        else
            st.side[guid.GetRawValue()] = side & 1;
        st.any.store(!st.side.empty(), std::memory_order_release);
    }

    inline void ClearAll()
    {
        State& st = S();
        std::lock_guard<std::mutex> lock(st.m);
        st.side.clear();
        st.conf[0].clear();
        st.conf[1].clear();
        st.hits.clear();
        st.any.store(false, std::memory_order_release);
    }

    // True and the value when this bot has an override for the key.
    inline bool Lookup(ObjectGuid guid, char const* key, double& out)
    {
        State& st = S();
        if (!st.any.load(std::memory_order_acquire))
            return false;
        std::lock_guard<std::mutex> lock(st.m);
        auto it = st.side.find(guid.GetRawValue());
        if (it == st.side.end())
            return false;
        std::string k = Lower(key);
        ++st.hits[k];
        auto c = st.conf[it->second].find(k);
        if (c == st.conf[it->second].end())
            return false;
        out = c->second;
        return true;
    }

    inline int GetInt(ObjectGuid guid, char const* key, int dflt)
    {
        double d;
        return Lookup(guid, key, d) ? int(d) : dflt;
    }

    inline float GetFloat(ObjectGuid guid, char const* key, float dflt)
    {
        double d;
        return Lookup(guid, key, d) ? float(d) : dflt;
    }

    inline bool GetBool(ObjectGuid guid, char const* key, bool dflt)
    {
        double d;
        return Lookup(guid, key, d) ? d != 0.0 : dflt;
    }

    // Keys of one side's items (lower case) that no overridden bot ever asked for: a typo or a switch that is not
    // wired to BgSideConf. Bench report.
    inline std::string UnusedKeys(int side)
    {
        State& st = S();
        std::lock_guard<std::mutex> lock(st.m);
        std::string out;
        for (auto const& kv : st.conf[side & 1])
            if (!st.hits.count(kv.first))
                out += (out.empty() ? "" : ",") + kv.first;
        return out;
    }

    inline std::string ItemsText(int side)
    {
        State& st = S();
        std::lock_guard<std::mutex> lock(st.m);
        std::string out;
        for (auto const& kv : st.conf[side & 1])
            out += (out.empty() ? "" : ",") + kv.first + "=" + std::to_string(kv.second);
        return out;
    }
}

#endif
