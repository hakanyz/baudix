#ifndef AUTOACTIONWIDGET_H
#define AUTOACTIONWIDGET_H

#include <QWidget>
#include <QListWidget>
#include <QComboBox>
#include <QPushButton>
#include <QSettings>
#include <QByteArray>
#include <QString>
#include <QList>
#include <QHash>
#include <QElapsedTimer>

struct AutoActionRule
{
    bool enabled = true;
    QString name;                         // Optional user-friendly name/tag for the rule
    QString triggerFormat = "ASCII";      // "ASCII" or "HEX"
    QString triggerMatchMode = "Contains"; // "Contains" or "Exact"
    QString triggerText;

    QString actionType = "SendASCII";     // "SendASCII", "SendHEX", "StartLog", "StopLog", "ClearTerminal"
    QString actionText;
    QString lineEnding = "CRLF";          // "None", "CR", "LF", "CRLF" (for SendASCII)
    int delayMs = 0;                      // 0 .. 60000 ms
};

class AutoActionWidget : public QWidget
{
    Q_OBJECT

public:
    explicit AutoActionWidget(QWidget *parent = nullptr);
    ~AutoActionWidget() override;

    void loadSettings(QSettings& settings);
    void saveSettings(QSettings& settings);

    void setDualModeVisible(bool visible);

    // Evaluates incoming RX bytes against all enabled rules and triggers matching actions.
    void processIncomingData(const QByteArray& rxData, const QString& sourcePortLabel);

    static QByteArray parseHexString(const QString& hexText);
    static QByteArray formatActionPayload(const AutoActionRule& rule);
    static QByteArray triggerBytes(const AutoActionRule& rule);
    // previousFrames: frames of the same burst received just before rxData, oldest first. Incoming
    // data is split after every 0x0A, so a HEX pattern containing 0x0A may span several frames.
    static bool matchesRule(const AutoActionRule& rule, const QByteArray& rxData,
                            const QList<QByteArray>& previousFrames = {});

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

signals:
    // targetPort is "A", "B", or "Both"
    void sendRawPayloadRequested(const QByteArray& payload, const QString& targetPort);
    void startLoggingRequested();
    void stopLoggingRequested();
    void clearTerminalRequested(const QString& targetPort);

private slots:
    void onAddRule();
    void onEditSelectedRule();
    void onRemoveSelectedRule();
    void onToggleSelectedRule();
    void updateToggleButtonState();

private:
    struct RecentFrames {
        QList<QByteArray> frames;
        QElapsedTimer lastReceived;
    };

    QList<AutoActionRule> m_rules;
    QHash<QString, RecentFrames> m_recentFrames; // per source port
    QListWidget* m_rulesList = nullptr;
    QPushButton* m_btnAdd = nullptr;
    QPushButton* m_btnRemove = nullptr;
    QPushButton* m_toggleBtn = nullptr;
    QWidget* m_targetRow = nullptr;
    QComboBox* m_targetCombo = nullptr;
    bool m_dualMode = false;

    void setupUI();
    void clearListSelection();
    void refreshRuleListItem(int index);
    void rebuildRuleList();
    bool showRuleDialog(AutoActionRule& inOutRule, const QString& dialogTitle);
    void executeRuleAction(const AutoActionRule& rule, const QString& sourcePortLabel);
    QString resolveTargetPort(const QString& sourcePortLabel) const;

    static QString formatRuleSummary(const AutoActionRule& rule);
    static QString formatRuleTooltip(const AutoActionRule& rule);
};

#endif // AUTOACTIONWIDGET_H
