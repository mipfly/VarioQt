#ifndef NMEACHECKSUM_H
#define NMEACHECKSUM_H
#include <QByteArray>

// "$...*hh" with a correct XOR checksum; trailing CR/LF is the only decoration.
inline bool nmeaChecksumValid(QByteArray line)
{
    while (line.endsWith('\n') || line.endsWith('\r')) line.chop(1);
    const int n = line.size();
    if (n < 10 || n > 128 || line.at(0) != '$' || line.at(n - 3) != '*') return false;
    unsigned char sum = 0;
    for (int i = 1; i < n - 3; ++i) {
        const char c = line.at(i);
        if (c < 0x20 || c > 0x7e || c == '$' || c == '*') return false;
        sum ^= static_cast<unsigned char>(c);
    }
    bool ok = false;
    const QByteArray hex = line.right(2);
    if (hex.at(0) == ' ' || hex.at(0) == '+' || hex.at(0) == '-') return false;
    return hex.toUInt(&ok, 16) == sum && ok;
}

#endif // NMEACHECKSUM_H
