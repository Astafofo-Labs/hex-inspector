#include "../src/bytes.hpp"
#include <QTemporaryDir>
#include <iostream>
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x)) {                                                                                \
            std::cerr << "Failed at line " << __LINE__ << std::endl;                               \
            return 1;                                                                              \
        }                                                                                          \
    } while (false)
int main() {
    QTemporaryDir dir;
    CHECK(dir.isValid());
    QString a = dir.filePath("a"), b = dir.filePath("b");
    auto put = [](QString name, QByteArray data) {
        QFile f(name);
        return f.open(QIODevice::WriteOnly) && f.write(data) == data.size();
    };
    using namespace bytes;
    CHECK(pattern("00 aF 10", false).toHex() == "00af10");
    CHECK(pattern("0", false).isEmpty() && pattern("GG", false).isEmpty());
    CHECK(pattern("桜", true).toHex() == "e6a19c");
    CHECK(hex(0x100000000LL, 8) == "100000000");
    CHECK(put(a, {}) && put(b, {}));
    CHECK(scan(a, b, {}, 0) == -1 && scan(a, {}, "a", 0) == -1);
    QByteArray data(chunk - 1, 'x');
    data.append("ABCABC");
    CHECK(put(a, data));
    CHECK(scan(a, {}, "ABC", 0) == chunk - 1);
    CHECK(scan(a, {}, "ABC", chunk) == chunk + 2);
    CHECK(scan(a, {}, "ABC", chunk + 3) == chunk - 1);
    CHECK(scan(a, {}, "missing", 0) == -1);
    CHECK(scan(a, b, {}, 0) == 0);
    CHECK(put(b, data) && scan(a, b, {}, 0) == -1);
    data[257] = 'K';
    CHECK(put(b, data) && scan(a, b, {}, 258) == 257);
    data.append('!');
    CHECK(put(b, data) && scan(a, b, {}, 258) == data.size() - 1);
    CHECK(scan(b, a, {}, 258) == data.size() - 1);
    CHECK(put(a, QByteArray::fromHex("aa0012ff")));
    CHECK(scan(a, {}, pattern("00 12", false), 0) == 1);
    CHECK(put(b, QByteArray::fromHex("aa0012ff")));
    CHECK(scan(a, b, {}, 0) == -1);
    std::cout << "All byte operations passed\n";
}
