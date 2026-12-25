#pragma once

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>

struct OverlayConfig {
    bool visible = true;
    bool interactive = false; // false = click-through HUD, true = drag/edit UI

    // Crosshair
    bool show_crosshair = true;
    bool show_dot = true;
    float gap = 6.0f;
    float length = 10.0f;
    float thickness = 2.0f;
    float dot_radius = 2.0f;
    float color[4] = { 0.15f, 1.0f, 0.45f, 0.95f };
    bool outline = true;

    // Notes
    bool show_notes = false;
    char notes[4096] = "Server / IP:\nCallouts:\nBuild order:\n";
};

inline std::string EscapeJson(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 16);
    for (char c : s) {
        switch (c) {
            case '\\': out += "\\\\"; break;
            case '"':  out += "\\\""; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:   out += c; break;
        }
    }
    return out;
}

inline bool SavePreset(const std::string& path, const OverlayConfig& cfg) {
    std::ofstream f(path, std::ios::trunc);
    if (!f.is_open()) return false;

    f << "{\n";
    f << "  \"show_crosshair\": " << (cfg.show_crosshair ? "true" : "false") << ",\n";
    f << "  \"show_dot\": " << (cfg.show_dot ? "true" : "false") << ",\n";
    f << "  \"outline\": " << (cfg.outline ? "true" : "false") << ",\n";
    f << "  \"gap\": " << cfg.gap << ",\n";
    f << "  \"length\": " << cfg.length << ",\n";
    f << "  \"thickness\": " << cfg.thickness << ",\n";
    f << "  \"dot_radius\": " << cfg.dot_radius << ",\n";
    f << "  \"color\": [" << cfg.color[0] << ", " << cfg.color[1] << ", "
      << cfg.color[2] << ", " << cfg.color[3] << "],\n";
    f << "  \"notes\": \"" << EscapeJson(cfg.notes) << "\"\n";
    f << "}\n";
    return true;
}

inline std::string UnescapeJson(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size()) {
            char n = s[++i];
            if (n == 'n') out += '\n';
            else if (n == 'r') out += '\r';
            else if (n == 't') out += '\t';
            else out += n;
        } else {
            out += s[i];
        }
    }
    return out;
}

inline bool LoadPreset(const std::string& path, OverlayConfig& cfg) {
    std::ifstream f(path);
    if (!f.is_open()) return false;

    std::ostringstream ss;
    ss << f.rdbuf();
    std::string text = ss.str();

    auto read_bool = [&](const char* key, bool& target) {
        auto pos = text.find(key);
        if (pos == std::string::npos) return;
        pos = text.find(':', pos);
        if (pos == std::string::npos) return;
        if (text.find("true", pos) < text.find(',', pos)) target = true;
        else if (text.find("false", pos) < text.find(',', pos)) target = false;
    };

    auto read_float = [&](const char* key, float& target) {
        auto pos = text.find(key);
        if (pos == std::string::npos) return;
        pos = text.find(':', pos);
        if (pos == std::string::npos) return;
        target = std::strtof(text.c_str() + pos + 1, nullptr);
    };

    read_bool("\"show_crosshair\"", cfg.show_crosshair);
    read_bool("\"show_dot\"", cfg.show_dot);
    read_bool("\"outline\"", cfg.outline);
    read_float("\"gap\"", cfg.gap);
    read_float("\"length\"", cfg.length);
    read_float("\"thickness\"", cfg.thickness);
    read_float("\"dot_radius\"", cfg.dot_radius);

    auto cpos = text.find("\"color\"");
    if (cpos != std::string::npos) {
        auto lb = text.find('[', cpos);
        if (lb != std::string::npos) {
            const char* p = text.c_str() + lb + 1;
            for (int i = 0; i < 4; ++i) {
                cfg.color[i] = std::strtof(p, const_cast<char**>(&p));
                const char* comma = std::strchr(p, ',');
                if (!comma) break;
                p = comma + 1;
            }
        }
    }

    auto npos = text.find("\"notes\"");
    if (npos != std::string::npos) {
        auto q1 = text.find(':', npos);
        q1 = (q1 == std::string::npos) ? std::string::npos : text.find('"', q1 + 1);
        if (q1 != std::string::npos) {
            std::string raw;
            for (size_t i = q1 + 1; i < text.size(); ++i) {
                if (text[i] == '\\' && i + 1 < text.size()) {
                    raw.push_back(text[i]);
                    raw.push_back(text[++i]);
                } else if (text[i] == '"') {
                    break;
                } else {
                    raw.push_back(text[i]);
                }
            }
            std::string unescaped = UnescapeJson(raw);
            std::snprintf(cfg.notes, sizeof(cfg.notes), "%s", unescaped.c_str());
        }
    }

    return true;
}
