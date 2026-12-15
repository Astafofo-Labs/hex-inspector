#include "bytes.hpp"
#include <QApplication>
#include <QBoxLayout>
#include <QComboBox>
#include <QDateTime>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontDatabase>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPixmap>
#include <QPushButton>
#include <QShortcut>
#include <QTableWidget>
#include <QTemporaryDir>
#include <memory>
using namespace bytes;

class Viewer : public QWidget {
    QString path, other, lastSearch;
    qint64 page = 0, selected = -1, total = 0, match = -1;
    qsizetype matchLen = 0;
    QByteArray a, b;
    bool light = false;
    QThread *worker = nullptr;
    QTableWidget *grid = new QTableWidget(16, 18);
    QLineEdit *query = new QLineEdit, *jump = new QLineEdit;
    QComboBox *mode = new QComboBox;
    QLabel *files = new QLabel, *offset = new QLabel, *values = new QLabel, *meta = new QLabel,
           *status = new QLabel, *pages = new QLabel, *comparison = new QLabel;
    QPushButton *prev, *next, *theme, *diff, *closeB, *stop, *load, *compare, *find;
    QFont mono = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    template <class F>
    QPushButton *button(QBoxLayout *row, QString text, F fn, QString shortcut = {}) {
        auto *p = new QPushButton(text);
        row->addWidget(p);
        connect(p, &QPushButton::clicked, this, fn);
        if (!shortcut.isEmpty()) {
            p->setShortcut(QKeySequence(shortcut));
            p->setToolTip(shortcut);
        }
        return p;
    }
    QLabel *label(QString text, QString name) {
        auto *l = new QLabel(text);
        l->setObjectName(name);
        return l;
    }
    void style() {
        const QString bg = light ? "#F2F2F3" : "#080808", fg = light ? "#131313" : "#E4E3E6",
                      panel = light ? "#FFFFFF" : "#131313", line = light ? "#CBCBCD" : "#323233",
                      muted = light ? "#515155" : "#B3B2B7";
        setStyleSheet(QString(R"(
        QWidget{color:%1;background:%2;font-size:13px}
        QPushButton,QComboBox,QLineEdit{border:1px solid %4;border-radius:6px;padding:8px 11px;background:%3}
        QPushButton:hover,QPushButton:focus,QLineEdit:focus,QComboBox:focus{border-color:%1}
        QPushButton:disabled{color:#757478}
        #primary{background:%1;color:%2;font-weight:bold}
        #title{font-size:25px;font-weight:700;letter-spacing:-1px}
        #tag{color:%5;font-size:11px;letter-spacing:2px}
        #file{font-size:17px;font-weight:600}
        #offset{font-size:21px;font-weight:bold}
        QTableWidget{background:%3;border:1px solid %4;alternate-background-color:%2;selection-background-color:%1;selection-color:%2}
        QTableWidget::item{border:none;padding:0}
        QHeaderView::section{background:%3;border:none;border-bottom:1px solid %4;color:%5;padding:9px 0}
        #side{border:1px solid %4;border-radius:8px;background:%3}
        #side QLabel{background:transparent}
        #status{color:%5}
        )")
                          .arg(fg, bg, panel, line, muted));
        theme->setText(light ? "Dark mode" : "Light mode");
        render();
    }
    void choose(bool second) {
        auto name = QFileDialog::getOpenFileName(this, second ? "Compare with" : "Open file");
        if (!name.isEmpty())
            openFile(name, second);
    }
    void openFile(QString name, bool second) {
        try {
            QFile f(name);
            bytes::open(f);
            if (second)
                other = name;
            else {
                path = name;
                other.clear();
            }
            page = 0;
            selected = -1;
            match = -1;
            lastSearch.clear();
            render();
        } catch (const std::exception &e) {
            status->setText(e.what());
        }
    }
    void inspect(qint64 i) {
        selected = i;
        offset->setText(i < 0 ? "—" : "0x" + hex(i, 8));
        QString out;
        for (int file = 0; file < (other.isEmpty() ? 1 : 2); ++file) {
            const auto &buf = file ? b : a;
            out += file ? "\nB   COMPARISON\n" : "A   ORIGINAL\n";
            qint64 n = i - page;
            if (n < 0 || n >= buf.size()) {
                out += "—\n";
                continue;
            }
            auto v = static_cast<unsigned char>(buf[n]);
            out += QString("HEX       %1\nDEC       %2\nBIN       %3\nASCII     %4\n")
                       .arg(hex(v))
                       .arg(v)
                       .arg(QString::number(v, 2).rightJustified(8, '0'))
                       .arg(v >= 33 && v <= 126 ? QString(QChar(v))
                            : v == 32           ? "Space"
                                                : "·");
        }
        values->setText(out);
    }
    void render() {
        QSignalBlocker block(grid);
        grid->clearContents();
        grid->clearSelection();
        const bool have = !path.isEmpty(), paired = !other.isEmpty();
        compare->setEnabled(have && !worker);
        diff->setEnabled(paired && !worker);
        closeB->setVisible(paired);
        find->setEnabled(have && !worker);
        prev->setEnabled(false);
        next->setEnabled(false);
        a.clear();
        b.clear();
        total = 0;
        const auto target = selected;
        inspect(-1);
        if (!have) {
            files->setText("Open a file to inspect its bytes");
            status->setText(
                "Ctrl+O   Open file     /     Ctrl+F   Search     /     Ctrl+G   Go to offset");
            meta->setText("No file open");
            return;
        }
        QFile first(path), second(other);
        try {
            bytes::open(first);
            if (paired)
                bytes::open(second);
            total = std::max(first.size(), paired ? second.size() : qint64(0));
            page = std::min(page, (std::max<qint64>(total, 1) - 1) / pageSize * pageSize);
            a = bytes::read(first, page, pageSize);
            if (paired)
                b = bytes::read(second, page, pageSize);
        } catch (const std::exception &e) {
            status->setText(e.what());
            return;
        }
        QFileInfo info(path);
        files->setText("A   " + info.fileName().left(42) +
                       (paired ? "      /      B   " + QFileInfo(other).fileName().left(34) : ""));
        files->setToolTip(path + "\n" + other);
        meta->setText(QString("A   %1 bytes\n%2")
                          .arg(first.size())
                          .arg(info.lastModified().toString("dd MMM yyyy · HH:mm")) +
                      (paired ? "\nB   " + QString::number(second.size()) + " bytes" : ""));
        auto cell = [&](int row, int col, QString text) {
            auto *it = new QTableWidgetItem(text);
            if (col == 0 || col == 17)
                it->setFlags(Qt::ItemIsEnabled);
            it->setTextAlignment(Qt::AlignCenter);
            grid->setItem(row, col, it);
            return it;
        };
        int changed = 0;
        for (int r = 0; r < 16; r++) {
            if (page + r * 16 >= total)
                break;
            cell(r, 0, hex(page + r * 16, 8))->setForeground(QColor(light ? "#515155" : "#919195"));
            QString ascii;
            for (int c = 0; c < 16; ++c) {
                int n = 16 * r + c;
                if (page + n >= total)
                    break;
                const bool inA = n < a.size();
                unsigned char v = inA ? static_cast<unsigned char>(a[n]) : 0;
                auto *it = cell(r, c + 1, inA ? hex(v) : "—");
                ascii += v >= 32 && v <= 126 ? QChar(v) : QChar(0x00B7);
                if (paired && differs(a, b, n)) {
                    ++changed;
                    it->setBackground(QColor(light ? "#C6C6CA" : "#444448"));
                    it->setToolTip("B: " + (n < b.size() ? hex(static_cast<unsigned char>(b[n]))
                                                         : QString("missing")));
                    auto f = mono;
                    f.setBold(true);
                    it->setFont(f);
                }
                if (match >= 0 && page + n >= match && page + n - match < matchLen) {
                    it->setBackground(QColor("#B3B2B7"));
                    it->setForeground(QColor("#080808"));
                }
            }
            cell(r, 17, ascii.leftJustified(16, ' '));
        }
        prev->setEnabled(page > 0);
        next->setEnabled(total - page > pageSize);
        pages->setText(QString("Page %1 / %2")
                           .arg(page / pageSize + 1)
                           .arg((std::max<qint64>(1, total) - 1) / pageSize + 1));
        comparison->setText(paired ? QString("%1 differences on page").arg(changed) : "");
        status->setText(
            !total   ? "Empty file"
            : paired ? "Shaded cells differ   ·   — missing in A   ·   Select a byte to compare"
                     : "Read only   /   Select a byte to inspect it");
        if (total) {
            selected =
                (target < page || target - page >= pageSize || target >= total) ? page : target;
            int n = int(selected - page);
            grid->setCurrentCell(n / 16, 1 + n % 16);
            inspect(selected);
        }
    }
    void go(qint64 n) {
        if (n < 0 || n >= total) {
            status->setText("Offset outside the file.");
            return;
        }
        page = n / pageSize * pageSize;
        selected = n;
        render();
    }
    void search(bool differences) {
        if (worker || path.isEmpty() || (differences && other.isEmpty()))
            return;
        auto key = pattern(query->text(), mode->currentIndex() == 1);
        if (!differences && key.isEmpty()) {
            status->setText("Enter text or a complete hex sequence such as 48 65 78.");
            return;
        }
        const QString id =
            differences ? "diff" : "search" + QString::number(mode->currentIndex()) + query->text();
        qint64 start = lastSearch == id ? selected + 1 : std::max<qint64>(selected, 0);
        if (differences)
            key.clear();
        auto result = std::make_shared<qint64>(-1);
        worker =
            QThread::create([result, x = path, y = differences ? other : QString(), key, start] {
                try {
                    *result = scan(x, y, key, start);
                } catch (...) {
                    *result = -3;
                }
            });
        for (auto *p : {load, compare, find, diff, closeB})
            p->setEnabled(false);
        stop->show();
        status->setText("Scanning…");
        connect(worker, &QThread::finished, this, [this, result, key, id, differences, start] {
            worker->deleteLater();
            worker = nullptr;
            stop->hide();
            load->setEnabled(true);
            closeB->setEnabled(true);
            match = *result;
            matchLen = key.size();
            if (match >= 0) {
                lastSearch = id;
                selected = match;
                page = match / pageSize * pageSize;
            } else
                lastSearch.clear();
            render();
            if (match < 0)
                status->setText(match == -2   ? "Cancelled"
                                : match == -3 ? "Read failed"
                                : differences ? "Files are identical."
                                              : "No matches.");
            else
                status->setText(QString(differences ? "Difference" : "Match") + " at 0x" +
                                hex(match, 8) + (match < start ? "   ·   Wrapped" : ""));
        });
        worker->start();
    }

  public:
    Viewer() {
        setWindowTitle("AstaHex  /  Astafofo Labs");
        resize(1190, 820);
        auto *root = new QVBoxLayout(this);
        root->setContentsMargins(25, 22, 25, 22);
        root->setSpacing(14);
        auto line = [&] {
            auto *row = new QHBoxLayout;
            row->setSpacing(9);
            root->addLayout(row);
            return row;
        };
        auto *top = line();
        top->addWidget(label("AstaHex", "title"));
        top->addSpacing(8);
        top->addWidget(label("ASTAFOFO LABS   /   0.1", "tag"));
        top->addStretch();
        theme = button(top, "Light mode", [this] {
            light = !light;
            style();
        });
        compare = button(top, "Compare", [this] { choose(true); });
        load = button(top, "Open file", [this] { choose(false); }, "Ctrl+O");
        load->setObjectName("primary");
        auto *fileLine = line();
        files->setObjectName("file");
        files->setTextFormat(Qt::PlainText);
        files->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        fileLine->addWidget(files, 1);
        fileLine->addWidget(comparison);
        closeB = button(fileLine, "Close B", [this] {
            other.clear();
            lastSearch.clear();
            render();
        });
        auto *tools = line();
        mode->addItems({"Hex", "UTF-8"});
        tools->addWidget(mode);
        query->setPlaceholderText("Search bytes   e.g.  41 42 43");
        query->setMaxLength(4096);
        tools->addWidget(query, 1);
        connect(mode, &QComboBox::currentIndexChanged, this, [this](int i) {
            query->setPlaceholderText(i ? "Search text (case sensitive)"
                                        : "Search bytes   e.g.  41 42 43");
        });
        find = button(tools, "Find next", [this] { search(false); }, "F3");
        connect(query, &QLineEdit::returnPressed, this, [this] { search(false); });
        diff = button(tools, "Next difference", [this] { search(true); });
        stop = button(tools, "Cancel", [this] {
            if (worker)
                worker->requestInterruption();
        });
        stop->hide();
        jump->setPlaceholderText("Hex offset");
        jump->setMaxLength(18);
        jump->setFixedWidth(148);
        tools->addWidget(jump);
        auto navigate = [this] {
            bool ok = false;
            auto n = jump->text().trimmed().toLongLong(&ok, 16);
            go(ok ? n : -1);
        };
        button(tools, "Go", navigate);
        connect(jump, &QLineEdit::returnPressed, this, navigate);
        auto *body = new QHBoxLayout;
        body->setSpacing(16);
        root->addLayout(body, 1);
        mono.setPixelSize(13);
        grid->setFont(mono);
        grid->horizontalHeader()->setFont(mono);
        QStringList headers{"OFFSET"};
        for (int i = 0; i < 16; ++i)
            headers << hex(i);
        headers << "ASCII";
        grid->setHorizontalHeaderLabels(headers);
        grid->verticalHeader()->hide();
        grid->setShowGrid(false);
        grid->setAlternatingRowColors(true);
        grid->setEditTriggers(QAbstractItemView::NoEditTriggers);
        grid->setSelectionMode(QAbstractItemView::SingleSelection);
        grid->horizontalHeader()->setMinimumSectionSize(32);
        grid->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        for (int i : {0, 17}) {
            grid->horizontalHeader()->setSectionResizeMode(i, QHeaderView::Fixed);
            grid->setColumnWidth(i, i == 0 ? 145 : 162);
        }
        grid->verticalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        grid->verticalHeader()->setMinimumSectionSize(24);
        connect(grid, &QTableWidget::currentCellChanged, this, [this](int r, int c) {
            int i = r * 16 + c - 1;
            if (c > 0 && c < 17 && i < std::max(a.size(), b.size()))
                inspect(page + i);
        });
        body->addWidget(grid, 1);
        auto *side = new QFrame;
        side->setObjectName("side");
        side->setFixedWidth(235);
        body->addWidget(side);
        auto *col = new QVBoxLayout(side);
        col->setContentsMargins(18, 20, 18, 20);
        col->setSpacing(18);
        col->addWidget(label("BYTE INSPECTOR", "tag"));
        offset->setObjectName("offset");
        col->addWidget(offset);
        values->setFont(mono);
        values->setTextFormat(Qt::PlainText);
        values->setTextInteractionFlags(Qt::TextSelectableByMouse);
        col->addWidget(values);
        col->addStretch();
        col->addWidget(label("FILE DETAILS", "tag"));
        col->addWidget(meta);
        auto *bottom = line();
        status->setObjectName("status");
        bottom->addWidget(status, 1);
        bottom->addWidget(pages);
        prev = button(bottom, "← Previous", [this] { go(page - pageSize); });
        next = button(bottom, "Next →", [this] { go(page + pageSize); });
        new QShortcut(QKeySequence::Find, this, [this] {
            query->setFocus();
            query->selectAll();
        });
        new QShortcut(QKeySequence("Ctrl+G"), this, [this] {
            jump->setFocus();
            jump->selectAll();
        });
        style();
    }
    ~Viewer() {
        if (worker) {
            worker->requestInterruption();
            worker->wait();
            delete worker;
        }
    }
    bool smoke() {
        QTemporaryDir dir;
        if (!dir.isValid())
            return false;
        QByteArray data("AstaHex   /   ASTAFOFO LABS     ");
        for (int n = 0; n < 32; ++n)
            data += char(n);
        data += "File inspection sample          ";
        for (int n = 0; n < 256; ++n)
            data += char(n);
        for (auto name : {"sample.bin", "revision.bin"}) {
            QFile f(dir.filePath(name));
            if (!f.open(QIODevice::WriteOnly) || f.write(data) != data.size())
                return false;
            data[37] = 'A';
            data[38] = 'B';
            data[95] = 'Z';
        }
        openFile(dir.filePath("sample.bin"), false);
        openFile(dir.filePath("revision.bin"), true);
        go(37);
        if (selected != 37 || !values->text().contains("01000001"))
            return false;
        auto screenshot = qEnvironmentVariable("ASTAHEX_PREVIEW");
        QApplication::processEvents();
        if (!screenshot.isEmpty())
            grab().save(screenshot);
        theme->click();
        next->click();
        if (page != pageSize || !light)
            return false;
        prev->click();
        diff->click();
        auto wait = [this] {
            while (worker)
                QCoreApplication::processEvents();
        };
        wait();
        if (selected != 37)
            return false;
        query->setText("46 69 6C 65");
        find->click();
        wait();
        if (selected != 64)
            return false;
        closeB->click();
        return other.isEmpty();
    }
    void start(QString file) { openFile(file, false); }
};
int main(int argc, char **argv) {
    QApplication app(argc, argv);
    QApplication::setStyle("Fusion");
    Viewer ui;
    ui.show();
    const auto args = app.arguments();
    if (args.value(1) == "--smoke")
        return ui.smoke() ? 0 : 1;
    if (args.size() > 1)
        ui.start(args[1]);
    return app.exec();
}
