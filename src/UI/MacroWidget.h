#ifndef MACROWIDGET_H
#define MACROWIDGET_H

#include <QWidget>
#include <QListWidget>
#include <QLineEdit>
#include <QPushButton>
#include <QSettings>
#include <QComboBox>

class MacroWidget : public QWidget
{
    Q_OBJECT

public:
    explicit MacroWidget(QWidget *parent = nullptr);
    ~MacroWidget() override;

    void loadSettings(QSettings& settings);
    void saveSettings(QSettings& settings);

    // Shows/hides the "Send to: A / B / Both" target row (only relevant in Dual Mode).
    void setDualModeVisible(bool visible);
    // Updates the "Auto" option's label to reflect which port is currently active.
    void setActiveLabel(const QString& label);
    // Returns "Auto", "A", "B" or "Both".
    QString targetSelection() const;

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

signals:
    void macroSendRequested(const QString& text);

private:
    QListWidget* m_macrosList = nullptr;
    QPushButton* m_btnAdd = nullptr;
    QPushButton* m_btnRemove = nullptr;
    QPushButton* m_btnSend = nullptr;
    QWidget* m_targetRow = nullptr;
    QComboBox* m_targetCombo = nullptr;

    void setupUI();
    void clearListSelection();
};

#endif // MACROWIDGET_H
