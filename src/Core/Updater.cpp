#include "Updater.h"
#include <QNetworkRequest>
#include <QUrl>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QStandardPaths>
#include <QDebug>

Updater::Updater(QObject *parent) : QObject(parent)
{
    networkManager = new QNetworkAccessManager(this);
}

void Updater::checkForUpdates(bool silent)
{
    m_isSilent = silent;
    QString apiUrl = QString("https://api.github.com/repos/%1/%2/releases/latest").arg(repoOwner, repoName);
    QUrl url(apiUrl);
    QNetworkRequest request(url);
    
    // GitHub API requires a User-Agent header and handles redirects
    request.setRawHeader("User-Agent", "Baudix-Updater");
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    
    QNetworkReply* reply = networkManager->get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply](){ onCheckFinished(reply); });
    qDebug() << "Checking for updates at:" << apiUrl;
}

void Updater::onCheckFinished(QNetworkReply *reply)
{
    if (reply->error() != QNetworkReply::NoError) {
        if (!m_isSilent) {
            emit errorOccurred(reply->errorString());
        }
        reply->deleteLater();
        return;
    }

    QByteArray response = reply->readAll();
    QJsonDocument jsonDoc = QJsonDocument::fromJson(response);
    
    if (!jsonDoc.isNull() && jsonDoc.isObject()) {
        QJsonObject jsonObj = jsonDoc.object();
        
        if (jsonObj.contains("message") && jsonObj["message"].toString().contains("API rate limit")) {
            if (!m_isSilent) emit errorOccurred("GitHub API rate limit exceeded. Please try again later.");
            reply->deleteLater();
            return;
        }
        
        QString latestVersion = jsonObj["tag_name"].toString();
        if (latestVersion.isEmpty()) {
            if (!m_isSilent) emit errorOccurred("Could not determine the latest version from GitHub.");
            reply->deleteLater();
            return;
        }
        
        // Find the installer asset for current platform
        QString downloadUrl = jsonObj["html_url"].toString(); // fallback
        QJsonArray assets = jsonObj["assets"].toArray();
        for (const QJsonValue& val : assets) {
            QJsonObject asset = val.toObject();
            QString name = asset["name"].toString();
#ifdef Q_OS_WIN
            if (name.endsWith(".exe", Qt::CaseInsensitive)) {
                downloadUrl = asset["browser_download_url"].toString();
                break;
            }
#else
            if (name.endsWith(".deb", Qt::CaseInsensitive)) {
                downloadUrl = asset["browser_download_url"].toString();
                break;
            }
#endif
        }
        
        // Semantic version comparison (handles cases like v1.0.2 vs v1.0.10)
        auto isNewer = [](const QString& latest, const QString& current) {
            QString l = latest; l.remove('v');
            QString c = current; c.remove('v');
            QStringList lParts = l.split('.');
            QStringList cParts = c.split('.');
            for (int i = 0; i < std::max(lParts.size(), cParts.size()); ++i) {
                int lPart = i < lParts.size() ? lParts[i].toInt() : 0;
                int cPart = i < cParts.size() ? cParts[i].toInt() : 0;
                if (lPart > cPart) return true;
                if (lPart < cPart) return false;
            }
            return false;
        };

        if (isNewer(latestVersion, currentVersion)) {
            emit updateAvailable(latestVersion, downloadUrl, m_isSilent);
        } else {
            if (!m_isSilent) {
                emit noUpdateAvailable();
            }
        }
    } else {
        if (!m_isSilent) {
            emit errorOccurred("Invalid JSON response from GitHub API.");
        }
    }
    
    reply->deleteLater();
}

void Updater::downloadUpdate(const QString& downloadUrl)
{
    cancelDownload();

#ifdef Q_OS_WIN
    m_downloadFilePath = QStandardPaths::writableLocation(QStandardPaths::TempLocation) + "/Baudix_Update.exe";
#else
    m_downloadFilePath = QStandardPaths::writableLocation(QStandardPaths::TempLocation) + "/Baudix_Update.deb";
#endif
    m_downloadFile = new QFile(m_downloadFilePath);
    if (!m_downloadFile->open(QIODevice::WriteOnly)) {
        delete m_downloadFile;
        m_downloadFile = nullptr;
        emit downloadFailed("Could not open temp file for writing.");
        return;
    }

    QUrl url(downloadUrl);
    QNetworkRequest request(url);
    request.setRawHeader("User-Agent", "Baudix-Updater");
    
    // Follow redirects is important for GitHub asset downloads
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);

    m_downloadReply = networkManager->get(request);
    
    connect(m_downloadReply, &QNetworkReply::readyRead, this, [this](){
        if (m_downloadFile && m_downloadFile->isOpen()) {
            m_downloadFile->write(m_downloadReply->readAll());
        }
    });
    
    connect(m_downloadReply, &QNetworkReply::downloadProgress, this, &Updater::onDownloadProgress);
    connect(m_downloadReply, &QNetworkReply::finished, this, &Updater::onDownloadFinished);
}

void Updater::cancelDownload()
{
    if (m_downloadReply) {
        // Disconnect first: abort() emits finished() immediately
        m_downloadReply->disconnect(this);
        m_downloadReply->abort();
        m_downloadReply->deleteLater();
        m_downloadReply = nullptr;
    }

    if (m_downloadFile) {
        m_downloadFile->remove(); // also closes it
        delete m_downloadFile;
        m_downloadFile = nullptr;
    }
}

void Updater::onDownloadProgress(qint64 bytesReceived, qint64 bytesTotal)
{
    emit downloadProgress(bytesReceived, bytesTotal);
}

void Updater::onDownloadFinished()
{
    if (!m_downloadReply || !m_downloadFile) return;

    // Clean up before emitting, so a slot may start a new download
    QNetworkReply* reply = m_downloadReply;
    m_downloadReply = nullptr;
    reply->deleteLater();

    QString error;
    if (reply->error() != QNetworkReply::NoError) {
        error = reply->errorString();
    } else {
        m_downloadFile->write(reply->readAll());
        m_downloadFile->flush();
        // e.g. disk full: never hand over an incomplete installer
        if (m_downloadFile->error() != QFileDevice::NoError) error = m_downloadFile->errorString();
    }

    if (error.isEmpty()) {
        m_downloadFile->close();
    } else {
        m_downloadFile->remove();
    }
    delete m_downloadFile;
    m_downloadFile = nullptr;

    if (error.isEmpty()) {
        emit downloadFinished(m_downloadFilePath);
    } else {
        emit downloadFailed(error);
    }
}
