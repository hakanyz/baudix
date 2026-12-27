#include "DataColumnDelegate.h"
#include <QPainter>
#include <QApplication>
#include <QRegularExpression>

DataColumnDelegate::DataColumnDelegate(QObject *parent)
    : QStyledItemDelegate(parent)
{
}

void DataColumnDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    // Draw background/selection normally
    QStyleOptionViewItem opt = option;
    initStyleOption(&opt, index);
    
    painter->save();
    
    // Draw background
    QStyle *style = opt.widget ? opt.widget->style() : QApplication::style();
    style->drawPrimitive(QStyle::PE_PanelItemViewItem, &opt, painter, opt.widget);
    
    QString text = index.data(Qt::DisplayRole).toString();
    
    QRect textRect = opt.rect;
    textRect.adjust(5, 0, -5, 0); // Padding to match default table view padding
    painter->setClipRect(opt.rect); // Ensure text doesn't overflow cell bounds
    
    QFontMetrics fm(opt.font);
    int x = textRect.left();
    int y = textRect.top() + (textRect.height() - fm.height()) / 2 + fm.ascent();
    
    // Elide text if it's too long
    QString elidedText = fm.elidedText(text, Qt::ElideRight, textRect.width());
    
    QColor normalColor = index.data(Qt::ForegroundRole).value<QColor>();
    if (!normalColor.isValid()) {
        normalColor = opt.palette.text().color();
    }
    if (opt.state & QStyle::State_Selected) {
        normalColor = opt.palette.highlightedText().color();
    }
    QColor tagColor = QColor("#5c6370"); // Muted grey for control tags
    QColor rawByteColor = QColor("#d19a66"); // Orange for bytes that are not readable text
    if (opt.state & QStyle::State_Selected) {
        tagColor = normalColor; // Keep same color if selected so it's readable
        rawByteColor = normalColor;
    }
    
    painter->setFont(opt.font);
    
    auto drawPart = [&](const QString& part, const QColor& color) {
        if (part.isEmpty()) return;
        painter->setPen(color);
        painter->drawText(x, y, part);
        x += fm.horizontalAdvance(part);
    };

    // Control tags (<CR>, <LF>, <TAB>) and raw byte tags (<FF>) get their own colors
    static const QRegularExpression tagPattern("<(?:(CR|LF|TAB)|[0-9A-F]{2})>");
    qsizetype currentPos = 0;
    auto tags = tagPattern.globalMatch(elidedText);
    while (tags.hasNext()) {
        const QRegularExpressionMatch tag = tags.next();
        drawPart(elidedText.mid(currentPos, tag.capturedStart() - currentPos), normalColor);
        drawPart(tag.captured(), tag.hasCaptured(1) ? tagColor : rawByteColor);
        currentPos = tag.capturedEnd();
    }
    drawPart(elidedText.mid(currentPos), normalColor);
    
    painter->restore();
}
