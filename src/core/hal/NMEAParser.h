#pragma once

#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <cmath>

struct NMEAData {

    uint8_t hour = 0, minute = 0, second = 0;
    uint16_t year = 0;
    uint8_t month = 0, day = 0;
    bool timeValid = false;
    bool timeFromFix = false;

    double latitude = 0.0;
    double longitude = 0.0;
    double altitude = 0.0;
    bool locationValid = false;

    uint8_t satellites = 0;
    double hdop = 99.9;
    uint8_t fixQuality = 0;

    bool timeUpdated = false;
    bool locationUpdated = false;
};

class NMEAParser {
public:

    bool encode(char c) {
        if (c == '$') {

            _pos = 0;
            _checksum = 0;
            _checksumming = true;
            _complete = false;
            return false;
        }

        if (_pos >= SENTENCE_MAX - 1) {

            _pos = 0;
            return false;
        }

        if (c == '*') {

            _sentence[_pos] = '\0';
            _checksumming = false;
            _checksumIdx = 0;
            _receivedChecksum = 0;
            return false;
        }

        if (!_checksumming && _checksumIdx < 2) {

            _receivedChecksum = (_receivedChecksum << 4) | hexVal(c);
            _checksumIdx++;
            if (_checksumIdx == 2) {

                if (_receivedChecksum == _checksum) {
                    return parseSentence();
                }
            }
            return false;
        }

        if (c == '\r' || c == '\n') {
            _pos = 0;
            return false;
        }

        if (_checksumming) {
            _sentence[_pos++] = c;
            _checksum ^= (uint8_t)c;
        }

        return false;
    }

    const NMEAData& data() const { return _data; }
    NMEAData& data() { return _data; }

    void setParseLocation(bool enable) { _parseLocation = enable; }
    bool parseLocation() const { return _parseLocation; }

    uint32_t sentencesParsed() const { return _sentencesParsed; }
    uint32_t charsProcessed() const { return _charsProcessed; }

    bool feed(char c) {
        _charsProcessed++;
        return encode(c);
    }

private:
    static constexpr int SENTENCE_MAX = 96;
    static constexpr int MAX_FIELDS = 20;

    char _sentence[SENTENCE_MAX] = {};
    int _pos = 0;
    uint8_t _checksum = 0;
    bool _checksumming = false;
    uint8_t _receivedChecksum = 0;
    int _checksumIdx = 0;
    bool _complete = false;

    NMEAData _data;
    bool _parseLocation = false;
    uint32_t _sentencesParsed = 0;
    uint32_t _charsProcessed = 0;

    static uint8_t hexVal(char c) {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        return 0;
    }

    int splitFields(char* fields[], int maxFields) {
        int count = 0;
        char* p = _sentence;
        fields[count++] = p;
        while (*p && count < maxFields) {
            if (*p == ',') {
                *p = '\0';
                fields[count++] = p + 1;
            }
            p++;
        }
        return count;
    }

    bool parseSentence() {
        char* fields[MAX_FIELDS];
        int n = splitFields(fields, MAX_FIELDS);
        if (n < 1) return false;

        const char* type = fields[0];
        const char* suffix = type;
        if (strlen(type) >= 5) {
            suffix = type + 2;
        }

        bool parsed = false;
        if (strcmp(suffix, "RMC") == 0 && n >= 10) {
            parsed = parseRMC(fields, n);
        } else if (strcmp(suffix, "GGA") == 0 && n >= 10) {
            parsed = parseGGA(fields, n);
        }

        if (parsed) _sentencesParsed++;
        return parsed;
    }

    bool parseRMC(char* fields[], int n) {

        _data.timeValid = false;
        _data.timeUpdated = false;
        _data.timeFromFix = false;
        auto sixDigits = [](const char* value) {
            if (strlen(value) < 6) return false;
            for (int i = 0; i < 6; ++i) if (value[i] < '0' || value[i] > '9') return false;
            return true;
        };
        if (sixDigits(fields[1]) && n >= 10 && sixDigits(fields[9])) {
            _data.hour   = (fields[1][0] - '0') * 10 + (fields[1][1] - '0');
            _data.minute = (fields[1][2] - '0') * 10 + (fields[1][3] - '0');
            _data.second = (fields[1][4] - '0') * 10 + (fields[1][5] - '0');
            _data.day   = (fields[9][0] - '0') * 10 + (fields[9][1] - '0');
            _data.month = (fields[9][2] - '0') * 10 + (fields[9][3] - '0');
            int yy      = (fields[9][4] - '0') * 10 + (fields[9][5] - '0');
            _data.year  = 2000 + yy;
            const bool leap = (_data.year % 4 == 0 && (_data.year % 100 != 0 || _data.year % 400 == 0));
            static constexpr uint8_t monthDays[] = {31,28,31,30,31,30,31,31,30,31,30,31};
            _data.timeValid = _data.hour < 24 && _data.minute < 60 && _data.second < 60 &&
                _data.month >= 1 && _data.month <= 12 && _data.day >= 1 &&
                _data.day <= monthDays[_data.month - 1] + (_data.month == 2 && leap);
            _data.timeUpdated = _data.timeValid;
            _data.timeFromFix = _data.timeValid && fields[2][0] == 'A';
        }

        if (fields[2][0] != 'A') {
            _data.locationValid = false;
            _data.locationUpdated = true;
            return true;
        }

        if (_parseLocation) {

            _data.locationValid = false;
            _data.locationUpdated = true;
            if (!fields[3][0] || !fields[4][0] || !fields[5][0] || !fields[6][0])
                return true;

            if (strlen(fields[3]) > 0 && strlen(fields[4]) > 0) {
                _data.latitude = parseCoord(fields[3]);
                if (fields[4][0] == 'S') _data.latitude = -_data.latitude;
            }

            if (strlen(fields[5]) > 0 && strlen(fields[6]) > 0) {
                _data.longitude = parseCoord(fields[5]);
                if (fields[6][0] == 'W') _data.longitude = -_data.longitude;
                _data.locationValid = true;
                _data.locationUpdated = true;
            }
        }

        return true;
    }

    bool parseGGA(char* fields[], int n) {

        _data.fixQuality = atoi(fields[6]);
        _data.satellites = atoi(fields[7]);

        if (_parseLocation) {
            if (strlen(fields[8]) > 0) {
                _data.hdop = atof(fields[8]);
            }
            if (n >= 10 && strlen(fields[9]) > 0) {
                _data.altitude = atof(fields[9]);
            }
        }

        return true;
    }

    static double parseCoord(const char* s) {
        double raw = atof(s);
        int degrees = (int)(raw / 100.0);
        double minutes = raw - (degrees * 100.0);
        return degrees + minutes / 60.0;
    }
};
