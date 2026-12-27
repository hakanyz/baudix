#include "AutoActionWidget.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QPushButton>
#include <QLineEdit>
#include <QSpinBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QMenu>
#include <QTimer>
#include <QRegularExpression>
#include <QMessageBox>
#include <QAbstractItemView>
#include <QColor>
#include <QBrush>
#include <QApplication>
#include <QMouseEvent>

namespace {
// Frames further apart than this belong to separate messages and are never matched together.
constexpr int kBurstGapMs = 300;
// SerialPortController also splits at this size when no newline arrives.
constexpr int kMaxFrameSize = 2048;

bool continuesInNextFrame(const QByteArray& frame)
{
    return frame.endsWith('\n') || frame.size() >= kMaxFrameSize;
}
}

AutoActionWidget::AutoActionWidget(QWidget *parent)
    : QWidget(parent)
{
    setupUI();
    qApp->installEventFilter(this);
}

AutoActionWidget::~AutoActionWidget()
{
    qApp->removeEventFilter(this);
}

void AutoActionWidget::setupUI()
{
    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(6);
    mainLayout->setContentsMargins(6, 6, 6, 6);

    // Target selector row (only shown in Dual Mode)
    m_targetRow = new QWidget();
    QHBoxLayout* targetLayout = new QHBoxLayout(m_targetRow);
    targetLayout->setContentsMargins(0, 0, 0, 0);
    targetLayout->setSpacing(4);
    QLabel* targetLabel = new QLabel("Reply to:");
    targetLabel->setStyleSheet("color: #abb2bf; font-size: 11px;");
    m_targetCombo = new QComboBox();
    m_targetCombo->addItem("Same Port (Triggered)", "Same");
    m_targetCombo->addItem("Port A", "A");
    m_targetCombo->addItem("Port B", "B");
    m_targetCombo->addItem("Both", "Both");
    targetLayout->addWidget(targetLabel);
    targetLayout->addWidget(m_targetCombo, 1);
    mainLayout->addWidget(m_targetRow);
    m_targetRow->setVisible(false);

    // Rules list (no checkboxes, original text color when active, dimmed when disabled)
    m_rulesList = new QListWidget();
    m_rulesList->setContextMenuPolicy(Qt::CustomContextMenu);
    m_rulesList->setWordWrap(true);
    m_rulesList->setEditTriggers(QAbstractItemView::NoEditTriggers);

    // Double-click toggles the rule active/inactive
    connect(m_rulesList, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem*){
        onToggleSelectedRule();
    });

    connect(m_rulesList, &QListWidget::currentRowChanged, this, [this](int){
        updateToggleButtonState();
    });

    // Right-click menu matches Macros ("Add", "Edit", "Remove") + quick Enable/Disable
    connect(m_rulesList, &QListWidget::customContextMenuRequested, this, [this](const QPoint& pos){
        QListWidgetItem* clickedItem = m_rulesList->itemAt(pos);
        if (!clickedItem) {
            clearListSelection();
        }
        int row = m_rulesList->currentRow();
        bool hasSel = (row >= 0 && row < m_rules.size());

        QMenu menu(this);
        QAction* actAdd    = menu.addAction("Add");
        QAction* actEdit   = hasSel ? menu.addAction("Edit")   : nullptr;
        QAction* actToggle = hasSel ? menu.addAction(m_rules.at(row).enabled ? "Disable" : "Enable") : nullptr;
        QAction* actRemove = hasSel ? menu.addAction("Remove") : nullptr;

        QAction* chosen = menu.exec(m_rulesList->mapToGlobal(pos));
        if (chosen == actAdd) {
            onAddRule();
        } else if (actEdit && chosen == actEdit) {
            onEditSelectedRule();
        } else if (actToggle && chosen == actToggle) {
            onToggleSelectedRule();
        } else if (actRemove && chosen == actRemove) {
            onRemoveSelectedRule();
        }
    });

    mainLayout->addWidget(m_rulesList, 1);

    // Action buttons row (+ Add, - Remove) matching MacroWidget
    QHBoxLayout* opsLayout = new QHBoxLayout();
    opsLayout->setSpacing(4);

    m_btnAdd = new QPushButton("+ Add");
    m_btnAdd->setObjectName("smallBtn");
    m_btnAdd->setFocusPolicy(Qt::NoFocus);
    connect(m_btnAdd, &QPushButton::clicked, this, &AutoActionWidget::onAddRule);
    opsLayout->addWidget(m_btnAdd);

    m_btnRemove = new QPushButton("- Remove");
    m_btnRemove->setObjectName("smallBtn");
    m_btnRemove->setFocusPolicy(Qt::NoFocus);
    connect(m_btnRemove, &QPushButton::clicked, this, &AutoActionWidget::onRemoveSelectedRule);
    opsLayout->addWidget(m_btnRemove);

    mainLayout->addLayout(opsLayout);

    // Bottom primary button (same placement and style as "Send Selected" in Macros)
    m_toggleBtn = new QPushButton("Enable / Disable");
    m_toggleBtn->setObjectName("sendButton");
    m_toggleBtn->setFocusPolicy(Qt::NoFocus);
    connect(m_toggleBtn, &QPushButton::clicked, this, &AutoActionWidget::onToggleSelectedRule);
    mainLayout->addWidget(m_toggleBtn);

    updateToggleButtonState();
}

void AutoActionWidget::clearListSelection()
{
    if (!m_rulesList) return;
    m_rulesList->clearSelection();
    m_rulesList->setCurrentItem(nullptr);
    updateToggleButtonState();
}

bool AutoActionWidget::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::MouseButtonPress && m_rulesList && m_rulesList->currentItem()) {
        QWidget* clickedWidget = qobject_cast<QWidget*>(watched);
        if (clickedWidget) {
            // Do not clear selection when clicking a popup menu or our own action buttons
            if (qobject_cast<QMenu*>(clickedWidget) || qobject_cast<QMenu*>(clickedWidget->window())) {
                return QWidget::eventFilter(watched, event);
            }
            if (clickedWidget == m_btnAdd || clickedWidget == m_btnRemove || clickedWidget == m_toggleBtn) {
                return QWidget::eventFilter(watched, event);
            }

            if (clickedWidget == m_rulesList->viewport()) {
                auto* me = static_cast<QMouseEvent*>(event);
                if (!m_rulesList->indexAt(me->pos()).isValid()) {
                    clearListSelection();
                }
            } else if (!m_rulesList->isAncestorOf(clickedWidget) && clickedWidget != m_rulesList) {
                clearListSelection();
            }
        }
    }
    return QWidget::eventFilter(watched, event);
}

void AutoActionWidget::setDualModeVisible(bool visible)
{
    m_dualMode = visible;
    m_targetRow->setVisible(visible);
}

QString AutoActionWidget::resolveTargetPort(const QString& sourcePortLabel) const
{
    if (!m_dualMode) {
        return "A";
    }
    QString sel = m_targetCombo->currentData().toString();
    if (sel == "A" || sel == "B" || sel == "Both") {
        return sel;
    }
    return sourcePortLabel; // "Same" -> reply to whichever port triggered the rule
}

QByteArray AutoActionWidget::parseHexString(const QString& hexText)
{
    QByteArray data;
    if (hexText.isEmpty()) return data;

    QString combined;
    const QStringList tokens = hexText.split(QRegularExpression("[\\s,]+"), Qt::SkipEmptyParts);
    for (QString token : tokens) {
        if (token.startsWith("0x", Qt::CaseInsensitive)) token.remove(0, 2);
        token.remove(QRegularExpression("[^0-9a-fA-F]"));
        if (token.isEmpty()) continue;
        if (token.length() % 2 != 0) token.prepend('0');
        combined += token;
    }

    for (int i = 0; i < combined.length(); i += 2) {
        bool ok = false;
        uint byteVal = combined.mid(i, 2).toUInt(&ok, 16);
        if (ok) data.append(static_cast<char>(byteVal));
    }
    return data;
}

QByteArray AutoActionWidget::formatActionPayload(const AutoActionRule& rule)
{
    if (rule.actionType == "SendHEX") {
        return parseHexString(rule.actionText);
    }

    QByteArray data = rule.actionText.toUtf8();
    if (rule.lineEnding == "CR") {
        data.append('\r');
    } else if (rule.lineEnding == "LF") {
        data.append('\n');
    } else if (rule.lineEnding == "CRLF") {
        data.append("\r\n");
    }
    return data;
}

QByteArray AutoActionWidget::triggerBytes(const AutoActionRule& rule)
{
    return rule.triggerFormat == "HEX" ? parseHexString(rule.triggerText) : rule.triggerText.toUtf8();
}

bool AutoActionWidget::matchesRule(const AutoActionRule& rule, const QByteArray& rxData,
                                   const QList<QByteArray>& previousFrames)
{
    if (!rule.enabled || rxData.isEmpty()) return false;

    const QByteArray pattern = triggerBytes(rule);
    if (pattern.isEmpty()) return false;

    if (rule.triggerMatchMode == "Exact") {
        if (rxData == pattern) return true;

        if (rule.triggerFormat != "HEX") {
            QByteArray stripped = rxData;
            while (stripped.endsWith('\r') || stripped.endsWith('\n')) {
                stripped.chop(1);
            }
            return stripped == pattern;
        }

        // The pattern may consist of several whole frames, e.g. AA 0A 01 arrives as AA 0A + 01
        QByteArray joined = rxData;
        for (qsizetype i = previousFrames.size() - 1; i >= 0 && joined.size() < pattern.size(); --i) {
            if (!continuesInNextFrame(previousFrames.at(i))) return false;
            joined.prepend(previousFrames.at(i));
        }
        return joined == pattern;
    }

    if (rxData.contains(pattern)) return true;

    // Look for a match that starts in an earlier frame and ends in this one
    const qsizetype overlap = pattern.size() - 1;
    QByteArray tail;
    for (qsizetype i = previousFrames.size() - 1; i >= 0 && tail.size() < overlap; --i) {
        if (!continuesInNextFrame(previousFrames.at(i))) break;
        tail.prepend(previousFrames.at(i));
    }
    return !tail.isEmpty() && (tail.right(overlap) + rxData.left(overlap)).contains(pattern);
}

void AutoActionWidget::processIncomingData(const QByteArray& rxData, const QString& sourcePortLabel)
{
    if (rxData.isEmpty() || m_rules.isEmpty()) return;

    RecentFrames& recent = m_recentFrames[sourcePortLabel];
    if (recent.lastReceived.isValid() && recent.lastReceived.hasExpired(kBurstGapMs)) {
        recent.frames.clear();
    }
    recent.lastReceived.start();

    // Work on copies: an action may open a message box, and more data can arrive while it is open
    const QList<AutoActionRule> rules = m_rules;
    const QList<QByteArray> previousFrames = recent.frames;

    // Keep only as much as the longest pattern can reach back
    qsizetype longestPattern = 0;
    for (const AutoActionRule& rule : rules) {
        if (rule.enabled) longestPattern = qMax(longestPattern, triggerBytes(rule).size());
    }
    recent.frames.append(rxData);
    qsizetype total = 0;
    for (const QByteArray& frame : std::as_const(recent.frames)) total += frame.size();
    while (!recent.frames.isEmpty() && total - recent.frames.first().size() >= longestPattern) {
        total -= recent.frames.takeFirst().size();
    }

    for (const AutoActionRule& rule : rules) {
        if (!matchesRule(rule, rxData, previousFrames)) continue;

        if (rule.delayMs > 0) {
            AutoActionRule ruleCopy = rule;
            QString portCopy = sourcePortLabel;
            QTimer::singleShot(rule.delayMs, this, [this, ruleCopy, portCopy](){
                executeRuleAction(ruleCopy, portCopy);
            });
        } else {
            executeRuleAction(rule, sourcePortLabel);
        }
    }
}

void AutoActionWidget::executeRuleAction(const AutoActionRule& rule, const QString& sourcePortLabel)
{
    // Port B is hidden and disconnected in single mode. Late data or a delayed action from it
    // must not end up on Port A.
    if (!m_dualMode && sourcePortLabel == "B") return;

    QString targetPort = resolveTargetPort(sourcePortLabel);

    if (rule.actionType == "SendASCII" || rule.actionType == "SendHEX") {
        QByteArray payload = formatActionPayload(rule);
        if (!payload.isEmpty()) {
            emit sendRawPayloadRequested(payload, targetPort);
        }
    } else if (rule.actionType == "StartLog") {
        emit startLoggingRequested();
    } else if (rule.actionType == "StopLog") {
        emit stopLoggingRequested();
    } else if (rule.actionType == "ClearTerminal") {
        emit clearTerminalRequested(targetPort);
    }
}

QString AutoActionWidget::formatRuleSummary(const AutoActionRule& rule)
{
    if (!rule.name.trimmed().isEmpty()) {
        return rule.name.trimmed();
    }

    QString trigPrefix = (rule.triggerFormat == "HEX") ? "[HEX] " : "";
    QString trigStr = (rule.triggerFormat == "HEX")
        ? rule.triggerText.toUpper()
        : QString("\"%1\"").arg(rule.triggerText);

    QString actStr;
    if (rule.actionType == "SendASCII") {
        actStr = QString("\"%1\"").arg(rule.actionText);
    } else if (rule.actionType == "SendHEX") {
        actStr = QString("[HEX] %1").arg(rule.actionText.toUpper());
    } else if (rule.actionType == "StartLog") {
        actStr = "⏺ Start Record";
    } else if (rule.actionType == "StopLog") {
        actStr = "⏹ Stop Record";
    } else if (rule.actionType == "ClearTerminal") {
        actStr = "Clear Screen";
    }

    QString delayStr = (rule.delayMs > 0) ? QString(" (+%1ms)").arg(rule.delayMs) : "";
    return QString("%1%2 ➔ %3%4").arg(trigPrefix, trigStr, actStr, delayStr);
}

QString AutoActionWidget::formatRuleTooltip(const AutoActionRule& rule)
{
    QStringList lines;
    if (!rule.name.trimmed().isEmpty()) {
        lines << QString("Tag / Name: %1").arg(rule.name.trimmed());
    }
    lines << QString("Status: %1 (Double-click or press button below to toggle)").arg(rule.enabled ? "Active" : "Disabled");
    lines << QString("Trigger (%1 - %2): %3").arg(rule.triggerFormat, rule.triggerMatchMode, rule.triggerText);

    if (rule.actionType == "SendASCII") {
        lines << QString("Action: Send ASCII \"%1\" (Line-ending: %2)").arg(rule.actionText, rule.lineEnding);
    } else if (rule.actionType == "SendHEX") {
        lines << QString("Action: Send HEX [%1]").arg(rule.actionText.toUpper());
    } else if (rule.actionType == "StartLog") {
        lines << "Action: Start Logging";
    } else if (rule.actionType == "StopLog") {
        lines << "Action: Stop Logging";
    } else if (rule.actionType == "ClearTerminal") {
        lines << "Action: Clear Terminal Screen";
    }

    if (rule.delayMs > 0) {
        lines << QString("Delay: %1 ms").arg(rule.delayMs);
    }
    return lines.join("\n");
}

void AutoActionWidget::refreshRuleListItem(int index)
{
    if (index < 0 || index >= m_rules.size() || index >= m_rulesList->count()) return;

    const AutoActionRule& rule = m_rules.at(index);
    QListWidgetItem* item = m_rulesList->item(index);
    item->setText(formatRuleSummary(rule));
    item->setToolTip(formatRuleTooltip(rule));
    item->setForeground(rule.enabled ? QBrush() : QBrush(QColor("#5c6370")));
    updateToggleButtonState();
}

void AutoActionWidget::rebuildRuleList()
{
    m_rulesList->clear();
    for (int i = 0; i < m_rules.size(); ++i) {
        const AutoActionRule& rule = m_rules.at(i);
        QListWidgetItem* item = new QListWidgetItem(formatRuleSummary(rule));
        item->setToolTip(formatRuleTooltip(rule));
        item->setForeground(rule.enabled ? QBrush() : QBrush(QColor("#5c6370")));
        m_rulesList->addItem(item);
    }
    updateToggleButtonState();
}

void AutoActionWidget::onToggleSelectedRule()
{
    int row = m_rulesList->currentRow();
    if (row < 0 || row >= m_rules.size()) return;

    m_rules[row].enabled = !m_rules[row].enabled;
    refreshRuleListItem(row);
}

void AutoActionWidget::updateToggleButtonState()
{
    if (!m_toggleBtn) return;
    int row = m_rulesList ? m_rulesList->currentRow() : -1;
    if (row < 0 || row >= m_rules.size()) {
        m_toggleBtn->setText("Enable / Disable");
        return;
    }
    m_toggleBtn->setText(m_rules.at(row).enabled ? "Disable Selected" : "Enable Selected");
}

bool AutoActionWidget::showRuleDialog(AutoActionRule& inOutRule, const QString& dialogTitle)
{
    QDialog dialog(this);
    dialog.setWindowTitle(dialogTitle);
    dialog.setMinimumWidth(360);

    QVBoxLayout* rootLayout = new QVBoxLayout(&dialog);

    // --- Rule Name / Tag ---
    QFormLayout* topForm = new QFormLayout();
    topForm->setContentsMargins(2, 0, 2, 0);
    QLineEdit* nameInput = new QLineEdit(inOutRule.name, &dialog);
    nameInput->setPlaceholderText("Optional (e.g. Ping Reply, Bootloader)");
    topForm->addRow("Rule Name / Tag:", nameInput);
    rootLayout->addLayout(topForm);

    // --- Trigger Group ---
    QGroupBox* trigGroup = new QGroupBox("Trigger (When RX Receives)", &dialog);
    QFormLayout* trigForm = new QFormLayout(trigGroup);

    QComboBox* trigFormatCombo = new QComboBox(trigGroup);
    trigFormatCombo->addItems({"ASCII", "HEX"});
    trigFormatCombo->setCurrentText(inOutRule.triggerFormat);

    QComboBox* trigMatchCombo = new QComboBox(trigGroup);
    trigMatchCombo->addItem("Contains", "Contains");
    trigMatchCombo->addItem("Exact Match", "Exact");
    int matchIdx = trigMatchCombo->findData(inOutRule.triggerMatchMode);
    if (matchIdx >= 0) trigMatchCombo->setCurrentIndex(matchIdx);

    QLineEdit* trigInput = new QLineEdit(inOutRule.triggerText, trigGroup);

    auto updateTriggerPlaceholder = [trigFormatCombo, trigInput]() {
        if (trigFormatCombo->currentText() == "HEX") {
            trigInput->setPlaceholderText("e.g. AA 01 FF or 0xAA 0x01");
        } else {
            trigInput->setPlaceholderText("e.g. PING, BOOT>, login:");
        }
    };
    connect(trigFormatCombo, &QComboBox::currentTextChanged, &dialog, updateTriggerPlaceholder);
    updateTriggerPlaceholder();

    trigForm->addRow("Format:", trigFormatCombo);
    trigForm->addRow("Match Mode:", trigMatchCombo);
    trigForm->addRow("Trigger Pattern:", trigInput);
    rootLayout->addWidget(trigGroup);

    // --- Action Group ---
    QGroupBox* actGroup = new QGroupBox("Action (Automatic Response)", &dialog);
    QFormLayout* actForm = new QFormLayout(actGroup);

    QComboBox* actTypeCombo = new QComboBox(actGroup);
    actTypeCombo->addItem("Send ASCII", "SendASCII");
    actTypeCombo->addItem("Send HEX", "SendHEX");
    actTypeCombo->addItem("Start Logging", "StartLog");
    actTypeCombo->addItem("Stop Logging", "StopLog");
    actTypeCombo->addItem("Clear Terminal Screen", "ClearTerminal");
    int actIdx = actTypeCombo->findData(inOutRule.actionType);
    if (actIdx >= 0) actTypeCombo->setCurrentIndex(actIdx);

    QLabel* payloadLabel = new QLabel("Response Payload:", actGroup);
    QLineEdit* actInput = new QLineEdit(inOutRule.actionText, actGroup);

    QLabel* endingLabel = new QLabel("Line-ending:", actGroup);
    QComboBox* endingCombo = new QComboBox(actGroup);
    endingCombo->addItems({"None", "CR", "LF", "CRLF"});
    endingCombo->setCurrentText(inOutRule.lineEnding);

    QSpinBox* delaySpin = new QSpinBox(actGroup);
    delaySpin->setRange(0, 60000);
    delaySpin->setSingleStep(10);
    delaySpin->setSuffix(" ms");
    delaySpin->setValue(inOutRule.delayMs);
    delaySpin->setToolTip("Optional delay before executing the action (0 ms = immediate)");

    auto updateActionFields = [actTypeCombo, payloadLabel, actInput, endingLabel, endingCombo]() {
        QString type = actTypeCombo->currentData().toString();
        bool isSend = (type == "SendASCII" || type == "SendHEX");
        bool isAscii = (type == "SendASCII");

        payloadLabel->setVisible(isSend);
        actInput->setVisible(isSend);
        endingLabel->setVisible(isAscii);
        endingCombo->setVisible(isAscii);

        if (type == "SendHEX") {
            actInput->setPlaceholderText("e.g. 06 or AA 02 FF");
        } else if (type == "SendASCII") {
            actInput->setPlaceholderText("e.g. PONG, root, help");
        }
    };
    connect(actTypeCombo, &QComboBox::currentIndexChanged, &dialog, updateActionFields);
    updateActionFields();

    actForm->addRow("Action Type:", actTypeCombo);
    actForm->addRow(payloadLabel, actInput);
    actForm->addRow(endingLabel, endingCombo);
    actForm->addRow("Delay:", delaySpin);
    rootLayout->addWidget(actGroup);

    rootLayout->addSpacing(8);

    QDialogButtonBox* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, Qt::Horizontal, &dialog);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&]() {
        QString trigPattern = trigInput->text();
        if (trigPattern.isEmpty()) {
            QMessageBox::warning(&dialog, "Invalid Rule", "Please enter a Trigger Pattern.");
            trigInput->setFocus();
            return;
        }
        if (trigFormatCombo->currentText() == "HEX" && parseHexString(trigPattern).isEmpty()) {
            QMessageBox::warning(&dialog, "Invalid HEX Trigger", "Please enter valid hexadecimal bytes for the trigger.");
            trigInput->setFocus();
            return;
        }

        QString actType = actTypeCombo->currentData().toString();
        if (actType == "SendASCII" || actType == "SendHEX") {
            if (actInput->text().isEmpty()) {
                QMessageBox::warning(&dialog, "Invalid Rule", "Please enter a Response Payload to send.");
                actInput->setFocus();
                return;
            }
            if (actType == "SendHEX" && parseHexString(actInput->text()).isEmpty()) {
                QMessageBox::warning(&dialog, "Invalid HEX Payload", "Please enter valid hexadecimal bytes to send.");
                actInput->setFocus();
                return;
            }
        }

        dialog.accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    rootLayout->addWidget(buttons);

    if (dialog.exec() != QDialog::Accepted) {
        return false;
    }

    inOutRule.name = nameInput->text().trimmed();
    inOutRule.triggerFormat = trigFormatCombo->currentText();
    inOutRule.triggerMatchMode = trigMatchCombo->currentData().toString();
    inOutRule.triggerText = trigInput->text();
    inOutRule.actionType = actTypeCombo->currentData().toString();
    inOutRule.actionText = actInput->text();
    inOutRule.lineEnding = endingCombo->currentText();
    inOutRule.delayMs = delaySpin->value();
    return true;
}

void AutoActionWidget::onAddRule()
{
    AutoActionRule newRule;
    if (showRuleDialog(newRule, "Add Auto Action Rule")) {
        m_rules.append(newRule);
        rebuildRuleList();
        m_rulesList->setCurrentRow(m_rules.size() - 1);
    }
}

void AutoActionWidget::onEditSelectedRule()
{
    int row = m_rulesList->currentRow();
    if (row < 0 || row >= m_rules.size()) return;

    AutoActionRule editedRule = m_rules.at(row);
    if (showRuleDialog(editedRule, "Edit Auto Action Rule")) {
        m_rules[row] = editedRule;
        refreshRuleListItem(row);
    }
}

void AutoActionWidget::onRemoveSelectedRule()
{
    int row = m_rulesList->currentRow();
    if (row < 0 || row >= m_rules.size()) return;

    m_rules.removeAt(row);
    delete m_rulesList->takeItem(row);
    updateToggleButtonState();
}

void AutoActionWidget::saveSettings(QSettings& settings)
{
    settings.beginGroup("AutoActionWidget");
    settings.remove(""); // Clear old entries cleanly

    int count = m_rules.size();
    settings.setValue("RuleCount", count);
    for (int i = 0; i < count; ++i) {
        const AutoActionRule& r = m_rules.at(i);
        QString prefix = QString("Rule_%1/").arg(i);
        settings.setValue(prefix + "Enabled", r.enabled);
        settings.setValue(prefix + "Name", r.name);
        settings.setValue(prefix + "TriggerFormat", r.triggerFormat);
        settings.setValue(prefix + "TriggerMatchMode", r.triggerMatchMode);
        settings.setValue(prefix + "TriggerText", r.triggerText);
        settings.setValue(prefix + "ActionType", r.actionType);
        settings.setValue(prefix + "ActionText", r.actionText);
        settings.setValue(prefix + "LineEnding", r.lineEnding);
        settings.setValue(prefix + "DelayMs", r.delayMs);
    }

    settings.endGroup();
}

void AutoActionWidget::loadSettings(QSettings& settings)
{
    settings.beginGroup("AutoActionWidget");

    m_rules.clear();
    int count = settings.value("RuleCount", 0).toInt();
    for (int i = 0; i < count; ++i) {
        QString prefix = QString("Rule_%1/").arg(i);
        AutoActionRule r;
        r.enabled = settings.value(prefix + "Enabled", true).toBool();
        r.name = settings.value(prefix + "Name", "").toString();
        r.triggerFormat = settings.value(prefix + "TriggerFormat", "ASCII").toString();
        r.triggerMatchMode = settings.value(prefix + "TriggerMatchMode", "Contains").toString();
        r.triggerText = settings.value(prefix + "TriggerText", "").toString();
        r.actionType = settings.value(prefix + "ActionType", "SendASCII").toString();
        r.actionText = settings.value(prefix + "ActionText", "").toString();
        r.lineEnding = settings.value(prefix + "LineEnding", "CRLF").toString();
        r.delayMs = settings.value(prefix + "DelayMs", 0).toInt();
        if (!r.triggerText.isEmpty()) {
            m_rules.append(r);
        }
    }

    settings.endGroup();
    rebuildRuleList();
}
