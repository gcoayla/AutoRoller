// AutoRoller — pure C++ validation & security helpers (host-testable)
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace validation {

// Constant-time byte comparison to mitigate timing side channels on API tokens.
inline bool constantTimeEquals(const char* a, size_t la, const char* b, size_t lb) {
    if (!a) la = 0;
    if (!b) lb = 0;
    size_t diff = la ^ lb;
    size_t maxLen = (la > lb) ? la : lb;
    for (size_t i = 0; i < maxLen; ++i) {
        unsigned char ca = (i < la) ? static_cast<unsigned char>(a[i]) : 0;
        unsigned char cb = (i < lb) ? static_cast<unsigned char>(b[i]) : 0;
        diff |= static_cast<size_t>(ca ^ cb);
    }
    return diff == 0;
}

inline bool isValidHostname(const char* s) {
    if (!s) return false;
    size_t len = std::strlen(s);
    if (len == 0 || len > 32) return false;
    if (s[0] == '-' || s[len - 1] == '-') return false;
    for (size_t i = 0; i < len; ++i) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        bool ok = (c >= 'a' && c <= 'z') ||
                  (c >= 'A' && c <= 'Z') ||
                  (c >= '0' && c <= '9') ||
                  (c == '-');
        if (!ok) return false;
    }
    return true;
}

inline bool isValidMqttBaseTopic(const char* s) {
    if (!s) return false;
    size_t len = std::strlen(s);
    if (len == 0 || len > 64) return false;
    if (s[0] == '/' || s[len - 1] == '/') return false;
    for (size_t i = 0; i < len; ++i) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        // Reject MQTT wildcards, whitespace, control characters, and DEL.
        if (c <= 0x20 || c >= 0x7F) return false;
        if (c == '+' || c == '#') return false;
    }
    return true;
}

inline bool isValidBlePasskey(uint32_t pin) {
    return pin == 0 || (pin >= 100000u && pin <= 999999u);
}

inline bool isValidMqttPort(int32_t port) {
    return port >= 1 && port <= 65535;
}

// Strict signed 32-bit decimal integer parser.
// Rejects nullptr, "", whitespace, trailing garbage ("12abc", "stop"), and overflow.
inline bool parseStrictInt(const char* s, int32_t& out) {
    if (!s || s[0] == '\0') return false;
    size_t i = 0;
    bool neg = false;
    if (s[i] == '-') {
        neg = true;
        ++i;
    } else if (s[i] == '+') {
        ++i;
    }
    if (s[i] == '\0') return false;

    uint64_t acc = 0;
    const uint64_t limit = neg ? 2147483648ULL : 2147483647ULL;
    for (; s[i] != '\0'; ++i) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (c < '0' || c > '9') return false;
        uint64_t digit = static_cast<uint64_t>(c - '0');
        if (acc > (limit - digit) / 10ULL) return false;
        acc = acc * 10ULL + digit;
    }
    if (neg) {
        if (acc == 2147483648ULL) {
            out = INT32_MIN;
        } else {
            out = -static_cast<int32_t>(acc);
        }
    } else {
        out = static_cast<int32_t>(acc);
    }
    return true;
}

// Truncate UTF-8 string into dst[0..dstSize-1] on a complete codepoint boundary.
inline void utf8Truncate(char* dst, size_t dstSize, const char* src) {
    if (!dst || dstSize == 0) return;
    if (!src) {
        dst[0] = '\0';
        return;
    }
    size_t maxBytes = dstSize - 1;
    size_t outPos = 0;
    size_t i = 0;
    while (src[i] != '\0') {
        unsigned char lead = static_cast<unsigned char>(src[i]);
        size_t seqLen = 1;
        if ((lead & 0x80u) == 0x00u) {
            seqLen = 1;
        } else if ((lead & 0xE0u) == 0xC0u) {
            seqLen = 2;
        } else if ((lead & 0xF0u) == 0xE0u) {
            seqLen = 3;
        } else if ((lead & 0xF8u) == 0xF0u) {
            seqLen = 4;
        } else {
            // Invalid leading/continuation byte; skip it cleanly.
            ++i;
            continue;
        }

        // Verify all continuation bytes exist and match 10xxxxxx.
        bool validSeq = true;
        for (size_t k = 1; k < seqLen; ++k) {
            unsigned char cont = static_cast<unsigned char>(src[i + k]);
            if (cont == '\0' || (cont & 0xC0u) != 0x80u) {
                validSeq = false;
                break;
            }
        }
        if (!validSeq) {
            ++i;
            continue;
        }

        if (outPos + seqLen > maxBytes) break;
        std::memcpy(dst + outPos, src + i, seqLen);
        outPos += seqLen;
        i += seqLen;
    }
    dst[outPos] = '\0';
}

struct Limits {
    uint8_t open;
    uint8_t close;
};

inline bool isValidLimits(uint8_t open, uint8_t close) {
    return open < close && close <= 100;
}

inline Limits clampLimits(uint8_t open, uint8_t close) {
    if (open > 100) open = 100;
    if (close > 100) close = 100;
    if (open >= close) {
        return Limits{0, 100};
    }
    return Limits{open, close};
}

inline uint8_t clampPercentToLimits(uint8_t pct, uint8_t open, uint8_t close) {
    if (pct > 100) pct = 100;
    Limits lim = clampLimits(open, close);
    if (pct < lim.open) pct = lim.open;
    if (pct > lim.close) pct = lim.close;
    return pct;
}

inline bool isValidSchedule(uint8_t hour, uint8_t minute, uint8_t daysMask, uint8_t targetPct) {
    return hour <= 23 && minute <= 59 && (daysMask & 0x80u) == 0 && targetPct <= 100;
}

// Per-slot DST-safe deduplication state.
// Deduplicates strictly on local calendar tuple (tm_year, tm_yday, tm_hour, tm_min),
// so spring-forward 23h days still fire AND fall-back repeated hours do not double-fire.
struct ScheduleFireMark {
    int year = -1;
    int yday = -1;
    int hour = -1;
    int min  = -1;

    void reset() {
        year = -1;
        yday = -1;
        hour = -1;
        min  = -1;
    }

    bool alreadyFired(int y, int yd, int h, int m) const {
        return year == y && yday == yd && hour == h && min == m;
    }

    void markFired(int y, int yd, int h, int m) {
        year = y;
        yday = yd;
        hour = h;
        min  = m;
    }
};

}  // namespace validation
