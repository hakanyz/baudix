#include "ByteText.h"
#include <QChar>

namespace {

// Decodes the UTF-8 sequence starting at pos. Returns its length in bytes, or 0 if invalid.
int decodeUtf8(const QByteArray& data, qsizetype pos, char32_t& codePoint)
{
    const uchar lead = static_cast<uchar>(data[pos]);
    if (lead < 0x80) {
        codePoint = lead;
        return 1;
    }

    int length = 0;
    char32_t minimum = 0;
    if (lead >= 0xC2 && lead <= 0xDF)      { length = 2; minimum = 0x80;    codePoint = lead & 0x1F; }
    else if (lead >= 0xE0 && lead <= 0xEF) { length = 3; minimum = 0x800;   codePoint = lead & 0x0F; }
    else if (lead >= 0xF0 && lead <= 0xF4) { length = 4; minimum = 0x10000; codePoint = lead & 0x07; }
    else return 0;

    if (pos + length > data.size()) return 0;
    for (int i = 1; i < length; ++i) {
        const uchar next = static_cast<uchar>(data[pos + i]);
        if ((next & 0xC0) != 0x80) return 0;
        codePoint = (codePoint << 6) | (next & 0x3F);
    }

    const bool surrogate = codePoint >= 0xD800 && codePoint <= 0xDFFF;
    if (codePoint < minimum || codePoint > 0x10FFFF || surrogate) return 0;
    return length;
}

bool isReadable(char32_t codePoint)
{
    const QChar::Category category = QChar::category(codePoint);
    return QChar::isPrint(codePoint)
        && category != QChar::Separator_Line
        && category != QChar::Separator_Paragraph;
}

QString toText(const QByteArray& data, bool tagTabs)
{
    QString text;
    text.reserve(data.size());

    for (qsizetype i = 0; i < data.size();) {
        const char byte = data[i];
        if (byte == '\r') { text += QLatin1String("<CR>"); ++i; continue; }
        if (byte == '\n') { text += QLatin1String("<LF>"); ++i; continue; }
        if (byte == '\t') { text += tagTabs ? QLatin1String("<TAB>") : QLatin1String("\t"); ++i; continue; }

        char32_t codePoint = 0;
        const int length = decodeUtf8(data, i, codePoint);
        if (length > 0 && isReadable(codePoint)) {
            text += QString::fromUcs4(&codePoint, 1);
            i += length;
            continue;
        }

        const qsizetype end = i + qMax(1, length);
        for (; i < end; ++i) {
            text += QString::asprintf("<%02X>", static_cast<uchar>(data[i]));
        }
    }
    return text;
}

}

QString ByteText::toDisplay(const QByteArray& data)
{
    return toText(data, true);
}

QString ByteText::toLog(const QByteArray& data)
{
    qsizetype size = data.size();
    if (size > 0 && data[size - 1] == '\n') --size;
    if (size > 0 && data[size - 1] == '\r') --size;
    return toText(data.left(size), false);
}
