#pragma once
#include <QFile>
#include <QRegularExpression>
#include <QThread>
#include <algorithm>
#include <stdexcept>

namespace bytes {
constexpr qint64 pageSize = 256;
constexpr qint64 chunk = 1024 * 1024;
inline QString hex(qint64 n, int width = 2) {
    return QString::number(n, 16).toUpper().rightJustified(width, '0');
}
inline QByteArray pattern(QString value, bool text) {
    if (text)
        return value.toUtf8();
    value.remove(QRegularExpression("\\s+"));
    if (value.size() % 2 || value.contains(QRegularExpression("[^a-fA-F0-9]")))
        return {};
    return QByteArray::fromHex(value.toLatin1());
}
inline void open(QFile &f) {
    if (!f.open(QIODevice::ReadOnly) || f.isSequential())
        throw std::runtime_error("Cannot open this file for random access.");
}
inline QByteArray read(QFile &f, qint64 offset, qint64 length) {
    if (offset >= f.size())
        return {};
    length = std::min(length, f.size() - offset);
    if (!f.seek(offset))
        throw std::runtime_error("Seek failed.");
    auto buf = f.read(length);
    if (buf.size() != length)
        throw std::runtime_error("Read failed. Reopen the file.");
    return buf;
}
inline bool differs(const QByteArray &a, const QByteArray &b, qsizetype i) {
    if (i >= a.size() || i >= b.size())
        return i < std::max(a.size(), b.size());
    return a[i] != b[i];
}
// Search [start, end), then wrap. Overlap reads include patterns spanning chunks.
inline qint64 scan(QString path, QString other, QByteArray key, qint64 start) {
    QFile a(path), b(other);
    open(a);
    const bool diff = !other.isEmpty();
    if (diff)
        open(b);
    if (!diff && key.isEmpty())
        return -1;
    const auto end = std::max(a.size(), diff ? b.size() : qint64(0));
    start = std::clamp(start, qint64(0), end);
    for (int pass = 0; pass < 2; ++pass) {
        const qint64 limit = pass ? start : end;
        for (qint64 pos = pass ? 0 : start; pos < limit;) {
            if (QThread::currentThread()->isInterruptionRequested())
                return -2;
            const auto count = std::min(chunk, limit - pos);
            auto x = read(a, pos, count + (diff ? 0 : key.size() - 1));
            if (diff) {
                const auto y = read(b, pos, count);
                if (x != y)
                    for (qsizetype i = 0; i < std::max(x.size(), y.size()); ++i)
                        if (differs(x, y, i))
                            return pos + i;
            } else {
                const auto hit = x.indexOf(key);
                if (hit >= 0 && hit < count)
                    return pos + hit;
            }
            pos += count;
        }
    }
    return -1;
}
} // namespace bytes
