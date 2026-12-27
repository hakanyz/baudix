#ifndef LOGGINGWIDGET_H
#define LOGGINGWIDGET_H

#include <QWidget>
#include <QLineEdit>
#include <QPushButton>
#include <QFile>
#include <QTextStream>

class LoggingWidget : public QWidget
{
    Q_OBJECT

public:
    explicit LoggingWidget(QWidget *parent = nullptr);
    ~LoggingWidget();

    // Appends a formatted line to the log file (if logging is active)
    void appendLog(const QString& prefix, const QString& formattedData);

    // Used by Auto Action. If the log file can't be opened, the error is shown only once until
    // the user changes the filename or records manually, so repeated triggers don't pile up dialogs.
    void startLogging();
    void stopLogging();
    bool isLogging() const;

    // Documents/Baudix, created on demand. The working directory is not usable for this: for an
    // installed copy it is the program folder, which normal users can't write to.
    static QString defaultDirectory();

signals:
    void exportTerminalRequested();
    void sendFileRequested();

private slots:
    void onToggleLogging(bool checked);
    void onBrowseClicked();
    void onSendFileClicked();

private:
    QLineEdit* m_logFilename;
    QPushButton* m_btnLog;

    QFile* m_logFile;
    QTextStream* m_logStream;
    bool m_startedByRule = false;
    bool m_ruleErrorShown = false;

    void setupUI();
};

#endif // LOGGINGWIDGET_H
