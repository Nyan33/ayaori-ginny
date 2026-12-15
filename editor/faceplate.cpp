// SPDX-License-Identifier: GPL-3.0-only
// Build-only converter: original GPL JPEG decoded once, then embedded as a
// lossless PNG so the companion does not require Studio to ship qjpeg.
#include "faceplate.hpp"
#include <QCoreApplication>
#include <QSaveFile>
#include <QDebug>
int main(int argc,char** argv){
    QCoreApplication app(argc,argv);
    const auto args=app.arguments();
    if(args.size()!=3)return 1;
    QImageReader reader(args[1],"JPEG");
    if(reader.size()!=QSize(1440,624)){
        qWarning()<<"Expected a 1440 x 624 JPEG and a working Qt qjpeg reader:"<<reader.errorString();
        return 2;
    }
    const QImage original=reader.read().convertToFormat(QImage::Format_RGB32);
    QByteArray png;QBuffer out(&png);
    if(!out.open(QIODevice::WriteOnly) || !original.save(&out,"PNG"))return 3;
    auto bytes=chipui::plate::pack(png);
    if(chipui::faceplate(reinterpret_cast<const uint8_t*>(bytes.constData()),uint32_t(bytes.size()))
            .convertToFormat(QImage::Format_RGB32)!=original)return 4;
    QSaveFile file(args[2]);
    return file.open(QIODevice::WriteOnly) && file.write(bytes)==bytes.size() && file.commit()?0:5;
}
