#include "MacroWidget.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QMenu>
#include <QAbstractItemView>
#include <QApplication>
#include <QMouseEvent>

MacroWidget::MacroWidget(QWidget *parent)
    : QWidget(parent)
{
    setupUI();
    qApp->installEventFilter(this);
}

MacroWidget::~MacroWidget()
{
    qApp->removeEventFilter(this);
}

void MacroWidget::setupUI()
{
    QVBoxLayout *toolsLayout = new QVBoxLayout(this);
    toolsLayout->setSpacing(6);
    toolsLayout->setContentsMargins(6, 6, 6, 6);

    // Target selector, only shown when Dual Mode is active (two ports connected).
    m_targetRow = new QWidget();
    QHBoxLayout* targetLayout = new QHBoxLayout(m_targetRow);
    targetLayout->setContentsMargins(0, 0, 0, 0);
    targetLayout->setSpacing(4);
    QLabel* targetLabel = new QLabel("Send to:");
    targetLabel->setStyleSheet("color: #abb2bf; font-size: 11px;");
    m_targetCombo = new QComboBox();
    m_targetCombo->addItem("Auto (active port)", "Auto");
    m_targetCombo->addItem("Port A", "A");
    m_targetCombo->addItem("Port B", "B");
    m_targetCombo->addItem("Both", "Both");
    targetLayout->addWidget(targetLabel);
    targetLayout->addWidget(m_targetCombo, 1);
    toolsLayout->addWidget(m_targetRow);
    m_targetRow->setVisible(false);

    m_macrosList = new QListWidget();
    m_macrosList->setContextMenuPolicy(Qt::CustomContextMenu);
    m_macrosList->setWordWrap(true);
    // Double-click should only send the macro, never enter inline edit.
    // Editing is still reachable via the right-click "Edit" action below.
    m_macrosList->setEditTriggers(QAbstractItemView::NoEditTriggers);

    connect(m_macrosList, &QListWidget::itemDoubleClicked, [this](QListWidgetItem* item){
        if (!item->text().isEmpty()) emit macroSendRequested(item->text());
    });
    
    connect(m_macrosList, &QListWidget::customContextMenuRequested, [this](const QPoint& pos){
        QListWidgetItem* clickedItem = m_macrosList->itemAt(pos);
        if (!clickedItem) {
            clearListSelection();
        }
        QListWidgetItem* sel = m_macrosList->currentItem();
        QMenu menu(this);
        QAction* actAdd    = menu.addAction("Add");
        QAction* actEdit   = sel ? menu.addAction("Edit")   : nullptr;
        QAction* actRemove = sel ? menu.addAction("Remove") : nullptr;
        QAction* chosen = menu.exec(m_macrosList->mapToGlobal(pos));
        if (chosen == actAdd) {
            QListWidgetItem* newItem = new QListWidgetItem("");
            newItem->setFlags(newItem->flags() | Qt::ItemIsEditable);
            m_macrosList->addItem(newItem);
            m_macrosList->setCurrentItem(newItem);
            m_macrosList->editItem(newItem);
        } else if (actEdit && chosen == actEdit) {
            m_macrosList->editItem(sel);
        } else if (actRemove && chosen == actRemove) {
            delete sel;
        }
    });
    toolsLayout->addWidget(m_macrosList, 1);
    
    // Macro Action Buttons
    QHBoxLayout* macroOps = new QHBoxLayout();
    macroOps->setSpacing(4);
    
    m_btnAdd = new QPushButton("+ Add");
    m_btnAdd->setObjectName("smallBtn");
    m_btnAdd->setFocusPolicy(Qt::NoFocus);
    connect(m_btnAdd, &QPushButton::clicked, [this](){
        QListWidgetItem* newItem = new QListWidgetItem("");
        newItem->setFlags(newItem->flags() | Qt::ItemIsEditable);
        m_macrosList->addItem(newItem);
        m_macrosList->scrollToItem(newItem);
        m_macrosList->setCurrentItem(newItem);
        m_macrosList->editItem(newItem);
    });
    macroOps->addWidget(m_btnAdd);
    
    m_btnRemove = new QPushButton("- Remove");
    m_btnRemove->setObjectName("smallBtn");
    m_btnRemove->setFocusPolicy(Qt::NoFocus);
    connect(m_btnRemove, &QPushButton::clicked, [this](){
        QListWidgetItem* sel = m_macrosList->currentItem();
        if (sel) delete sel;
    });
    macroOps->addWidget(m_btnRemove);
    
    toolsLayout->addLayout(macroOps);

    // Send Selected button
    m_btnSend = new QPushButton("Send Selected");
    m_btnSend->setObjectName("sendButton"); // Style like the main send button
    m_btnSend->setFocusPolicy(Qt::NoFocus);
    connect(m_btnSend, &QPushButton::clicked, [this](){
        QListWidgetItem* sel = m_macrosList->currentItem();
        if (sel && !sel->text().isEmpty()) emit macroSendRequested(sel->text());
    });
    toolsLayout->addWidget(m_btnSend);
}

void MacroWidget::clearListSelection()
{
    if (!m_macrosList) return;
    m_macrosList->clearSelection();
    m_macrosList->setCurrentItem(nullptr);
}

bool MacroWidget::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::MouseButtonPress && m_macrosList && m_macrosList->currentItem()) {
        QWidget* clickedWidget = qobject_cast<QWidget*>(watched);
        if (clickedWidget) {
            if (qobject_cast<QMenu*>(clickedWidget) || qobject_cast<QMenu*>(clickedWidget->window())) {
                return QWidget::eventFilter(watched, event);
            }
            if (clickedWidget == m_btnAdd || clickedWidget == m_btnRemove || clickedWidget == m_btnSend) {
                return QWidget::eventFilter(watched, event);
            }

            if (clickedWidget == m_macrosList->viewport()) {
                auto* me = static_cast<QMouseEvent*>(event);
                if (!m_macrosList->indexAt(me->pos()).isValid()) {
                    clearListSelection();
                }
            } else if (!m_macrosList->isAncestorOf(clickedWidget) && clickedWidget != m_macrosList) {
                clearListSelection();
            }
        }
    }
    return QWidget::eventFilter(watched, event);
}

void MacroWidget::setDualModeVisible(bool visible)
{
    m_targetRow->setVisible(visible);
}

void MacroWidget::setActiveLabel(const QString& label)
{
    m_targetCombo->setItemText(0, QString("Auto (active: Port %1)").arg(label));
}

QString MacroWidget::targetSelection() const
{
    return m_targetCombo->currentData().toString();
}

void MacroWidget::saveSettings(QSettings& settings)
{
    settings.beginGroup("MacroWidget");
    
    int count = m_macrosList->count();
    settings.setValue("MacroCount", count);
    for (int i = 0; i < count; ++i) {
        settings.setValue(QString("Macro_%1").arg(i), m_macrosList->item(i)->text());
    }
    
    settings.endGroup();
}

void MacroWidget::loadSettings(QSettings& settings)
{
    settings.beginGroup("MacroWidget");
    
    m_macrosList->clear();
    int count = settings.value("MacroCount", 0).toInt();
    for (int i = 0; i < count; ++i) {
        QString text = settings.value(QString("Macro_%1").arg(i), "").toString();
        QListWidgetItem* item = new QListWidgetItem(text);
        item->setFlags(item->flags() | Qt::ItemIsEditable);
        m_macrosList->addItem(item);
    }
    
    settings.endGroup();
}
