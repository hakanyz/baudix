#ifndef BYTETEXT_H
#define BYTETEXT_H

#include <QByteArray>
#include <QString>

// Turns raw serial bytes into readable text without hiding anything: bytes that are not
// valid UTF-8 or not printable (line noise, wrong baud rate, binary data) are written as
// <XX> hex tags instead of replacement characters or dots.
namespace ByteText {

// For the terminal: CR, LF and TAB are shown as <CR>, <LF> and <TAB>.
QString toDisplay(const QByteArray& data);

// For log files: like toDisplay(), but one trailing line ending is dropped (the log adds
// its own) and tabs are kept as they are.
QString toLog(const QByteArray& data);

}

#endif // BYTETEXT_H
