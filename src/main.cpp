#include <QApplication>
#include <iostream>
#include <cstring>
#include "mainwindow.h"
#include "ipo_parser.h"
#include "ipo_dumper.h"

using namespace Inpa;

int main(int argc, char* argv[]) {
    // --dump <file.ipo> [--decompile]: disassemble and exit (no GUI)
    if (argc >= 3 && std::strcmp(argv[1], "--dump") == 0) {
        try {
            DumpOptions opts;
            bool decompile = false;
            bool sourceLevel = false;
            for (int i = 3; i < argc; ++i) {
                if (std::strcmp(argv[i], "--decompile") == 0) decompile = true;
                if (std::strcmp(argv[i], "--source") == 0) sourceLevel = true;
            }
            if (sourceLevel) opts.sourceLevel = true;
            else if (decompile) opts.decompile = true;

            auto ipo = parseIpoFile(argv[2]);
            IpoDumper dumper(ipo, opts);
            dumper.dump(std::cout);
            return 0;
        } catch (const std::exception& e) {
            std::cerr << "Error: " << e.what() << std::endl;
            return 1;
        }
    }

    QApplication app(argc, argv);
    app.setApplicationName("INPA Qt Runtime");

    MainWindow window;
    window.show();

    // If file passed as argument, load it
    if (argc > 1) {
        QString filepath = QString::fromLocal8Bit(argv[1]);
        auto* widget = window.findChild<InpaWidget*>();
        if (widget && widget->loadIpoFile(filepath)) {
            widget->start();
        }
    }

    return app.exec();
}
