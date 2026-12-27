#ifndef TERMINALWIDGET_H
#define TERMINALWIDGET_H

#include <QWidget>
#include <QTableView>
#include <QLabel>
#include "TerminalModel.h"
#include "BadgeDelegate.h"
#include "DataColumnDelegate.h"
#include <QMenu>
#include <QPushButton>
#include <QComboBox>
#include <QLineEdit>
#include <QPlainTextEdit>

class TerminalWidget : public QWidget
{
    Q_OBJECT

public:
    explicit TerminalWidget(QWidget *parent = nullptr);
    ~TerminalWidget() = default;

    // Adds a row to the terminal and returns the data as text for the log file (without prefix).
    QString appendData(const QString& prefix, const QByteArray& data);
    
    void clearTerminal();
    QString getTerminalText() const;
    void setBufferLimit(int limit);
    void setFontSize(int size);

private slots:
    void onSearchTextChanged(const QString &text);
    void onFindPrev();
    void onFindNext();
    void onClearClicked();
    void showContextMenu(const QPoint &pos);
    void copySelection();
    void onRowSelectionChanged(const QModelIndex &current, const QModelIndex &previous);
    void onRowDoubleClicked(const QModelIndex &index);

private:
    QTableView* m_tableView;
    TerminalModel* m_model;
    BadgeDelegate* m_delegate;
    DataColumnDelegate* m_dataDelegate;
    QPushButton* m_timestampCb;
    QComboBox* m_viewModeCombo;
    QLineEdit* m_searchBox;
    QLabel* m_matchCountLabel;
    QWidget* m_detailContainer;
    QPlainTextEdit* m_detailView;
    int m_currentMatchRow = -1;

    void setupUI();
    void navigateToMatch(int fromRow, bool forward);
    void updateMatchCount();
    void updateDetailPanel(const QModelIndex &index);
    static QString formatHexDump(const QByteArray &data);
};

#endif // TERMINALWIDGET_H
