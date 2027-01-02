#pragma once
#include <QFile>
#include <QDataStream>
#include <cmath>
static QString wave(const QString &path,double seconds,double frequency=440.0){
 QFile file(path);if(!file.open(QIODevice::WriteOnly))return {};
 const quint32 samples=quint32(44100*seconds),bytes=samples*2;
 QDataStream stream(&file);stream.setByteOrder(QDataStream::LittleEndian);
 stream.writeRawData("RIFF",4);stream<<quint32(36+bytes);stream.writeRawData("WAVEfmt ",8);stream<<quint32(16)<<quint16(1)<<quint16(1)<<quint32(44100)<<quint32(88200)<<quint16(2)<<quint16(16);stream.writeRawData("data",4);stream<<bytes;
 for(quint32 i=0;i<samples;i++)stream<<qint16(std::sin(i*frequency*2*3.141592653589793/44100)*4000);
 file.close();return path;
}
