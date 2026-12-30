/*
 *  Copyright (C) 2026 GIS-Labs
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 2 or (at your option)
 *  version 3 of the License.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "DeployKey.h"

#include "Utils.h"
#include "core/Entry.h"
#include "core/Group.h"

#ifdef KPXC_FEATURE_SSHAGENT
#include "sshagent/KeeAgentSettings.h"
#include "sshagent/OpenSSHKey.h"
#endif

#include <QCommandLineParser>
#include <QEventLoop>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QRegularExpression>
#include <QUrl>

const QCommandLineOption DeployKey::ServerOption =
    QCommandLineOption(QStringList() << "s" << "server",
                       QObject::tr("Append the public key to ~/.ssh/authorized_keys on <user@host> "
                                   "(like ssh-copy-id; uses the system ssh client)."),
                       QObject::tr("user@host"));

const QCommandLineOption DeployKey::PortOption =
    QCommandLineOption(QStringList() << "p" << "port", QObject::tr("SSH port of the server."), QObject::tr("port"));

const QCommandLineOption DeployKey::GitHubOption =
    QCommandLineOption(QStringList() << "github",
                       QObject::tr("Add the public key to the GitHub account whose token is the password "
                                   "of entry <token-entry>."),
                       QObject::tr("token-entry"));

const QCommandLineOption DeployKey::GitLabOption =
    QCommandLineOption(QStringList() << "gitlab",
                       QObject::tr("Add the public key to the GitLab account whose token is the password "
                                   "of entry <token-entry>. The entry URL selects the GitLab instance."),
                       QObject::tr("token-entry"));

const QCommandLineOption DeployKey::GitLabUrlOption =
    QCommandLineOption(QStringList() << "gitlab-url",
                       QObject::tr("GitLab base URL (default: URL of the token entry, else https://gitlab.com)."),
                       QObject::tr("url"));

const QCommandLineOption DeployKey::TitleOption =
    QCommandLineOption(QStringList() << "t" << "title",
                       QObject::tr("Key title on GitHub/GitLab (default: the key entry title)."),
                       QObject::tr("title"));

const QCommandLineOption DeployKey::PrintOption =
    QCommandLineOption(QStringList() << "print", QObject::tr("Print the public key to stdout."));

namespace
{
    struct HttpResult
    {
        int status = 0;
        QByteArray body;
        QString networkError;
    };

    HttpResult postJson(const QUrl& url, const QList<QPair<QByteArray, QByteArray>>& headers, const QJsonObject& body)
    {
        QNetworkAccessManager nam;
        QNetworkRequest request(url);
        request.setHeader(QNetworkRequest::ContentTypeHeader, QByteArray("application/json"));
        request.setRawHeader("User-Agent", "KeePassXC-GIS-deploy-key");
        request.setTransferTimeout(30000);
        for (const auto& header : headers) {
            request.setRawHeader(header.first, header.second);
        }

        QNetworkReply* reply = nam.post(request, QJsonDocument(body).toJson(QJsonDocument::Compact));
        QEventLoop loop;
        QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
        loop.exec();

        HttpResult result;
        result.status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        result.body = reply->readAll();
        if (result.status == 0) {
            result.networkError = reply->errorString();
        }
        reply->deleteLater();
        return result;
    }

    QString errorMessage(const HttpResult& result)
    {
        if (!result.networkError.isEmpty()) {
            return result.networkError;
        }
        auto doc = QJsonDocument::fromJson(result.body);
        QString detail;
        if (doc.isObject()) {
            auto message = doc.object().value("message");
            detail = message.isString() ? message.toString()
                                        : QString::fromUtf8(QJsonDocument(doc.object()).toJson(QJsonDocument::Compact));
        } else {
            detail = QString::fromUtf8(result.body.left(300));
        }
        return QObject::tr("HTTP %1: %2").arg(result.status).arg(detail);
    }

    Entry* findEntry(const QSharedPointer<Database>& db, const QString& path, QTextStream& err)
    {
        auto entry = db->rootGroup()->findEntryByPath(path);
        if (!entry) {
            err << QObject::tr("Could not find entry with path %1.").arg(path) << Qt::endl;
        }
        return entry;
    }
} // namespace

DeployKey::DeployKey()
{
    name = QString("deploy-key");
    description = QObject::tr("Deploy the public key of an SSH key entry to a server, GitHub or GitLab.");
    options.append(DeployKey::ServerOption);
    options.append(DeployKey::PortOption);
    options.append(DeployKey::GitHubOption);
    options.append(DeployKey::GitLabOption);
    options.append(DeployKey::GitLabUrlOption);
    options.append(DeployKey::TitleOption);
    options.append(DeployKey::PrintOption);
    positionalArguments.append({QString("entry"), QObject::tr("Path of the SSH key entry."), QString("")});
}

QString DeployKey::publicKeyOfEntry(Entry* entry, QString& error)
{
    static const QRegularExpression keyLine(R"(^(ssh-|ecdsa-|sk-)\S+ \S+)");

#ifdef KPXC_FEATURE_SSHAGENT
    KeeAgentSettings settings;
    if (settings.fromEntry(entry) && settings.keyConfigured()) {
        if (settings.selectedType() == "attachment") {
            auto pubName = settings.attachmentName() + ".pub";
            if (entry->attachments()->hasKey(pubName)) {
                auto pub = QString::fromUtf8(entry->attachments()->value(pubName)).trimmed();
                if (keyLine.match(pub).hasMatch()) {
                    return pub.section('\n', 0, 0).trimmed();
                }
            }
        }
        OpenSSHKey key;
        if (settings.toOpenSSHKey(entry, key, false) && !key.publicKey().isEmpty()) {
            return key.publicKey();
        }
        error = settings.errorString();
    }
#endif

    QStringList pubNames;
    for (const auto& name : entry->attachments()->keys()) {
        if (name.endsWith(".pub")) {
            pubNames << name;
        }
    }
    if (pubNames.size() == 1) {
        auto pub = QString::fromUtf8(entry->attachments()->value(pubNames.first())).trimmed().section('\n', 0, 0);
        if (keyLine.match(pub).hasMatch()) {
            return pub.trimmed();
        }
        error = QObject::tr("Attachment %1 does not contain an OpenSSH public key.").arg(pubNames.first());
    } else if (pubNames.size() > 1) {
        error = QObject::tr("Entry has several .pub attachments and no SSH agent settings; cannot pick one.");
    } else if (error.isEmpty()) {
        error = QObject::tr("Entry has no SSH key: no SSH agent settings and no .pub attachment.");
    }
    return {};
}

int DeployKey::executeWithDatabase(QSharedPointer<Database> database, QSharedPointer<QCommandLineParser> parser)
{
    auto& out = parser->isSet(Command::QuietOption) ? Utils::DEVNULL : Utils::STDOUT;
    auto& err = Utils::STDERR;

    const bool toServer = parser->isSet(ServerOption);
    const bool toGitHub = parser->isSet(GitHubOption);
    const bool toGitLab = parser->isSet(GitLabOption);
    const bool print = parser->isSet(PrintOption);
    if (!toServer && !toGitHub && !toGitLab && !print) {
        err << QObject::tr("Choose at least one target: --server, --github, --gitlab or --print.") << Qt::endl;
        return EXIT_FAILURE;
    }

    auto args = parser->positionalArguments();
    auto keyEntry = findEntry(database, args.at(1), err);
    if (!keyEntry) {
        return EXIT_FAILURE;
    }

    QString error;
    const QString publicKey = publicKeyOfEntry(keyEntry, error);
    if (publicKey.isEmpty()) {
        err << error << Qt::endl;
        return EXIT_FAILURE;
    }

    const QString title = parser->isSet(TitleOption) ? parser->value(TitleOption) : keyEntry->title();
    int failures = 0;

    if (print) {
        // public key goes to stdout even in quiet mode
        Utils::STDOUT << publicKey << Qt::endl;
    }

    if (toGitHub) {
        auto tokenEntry = findEntry(database, parser->value(GitHubOption), err);
        if (!tokenEntry) {
            ++failures;
        } else {
            auto token = tokenEntry->resolveMultiplePlaceholders(tokenEntry->password()).trimmed();
            auto result = postJson(QUrl("https://api.github.com/user/keys"),
                                   {{"Authorization", "Bearer " + token.toUtf8()},
                                    {"Accept", "application/vnd.github+json"},
                                    {"X-GitHub-Api-Version", "2022-11-28"}},
                                   {{"title", title}, {"key", publicKey}});
            if (result.status == 201) {
                out << QObject::tr("GitHub: key \"%1\" added.").arg(title) << Qt::endl;
            } else if (result.status == 422 && result.body.contains("already in use")) {
                out << QObject::tr("GitHub: key is already registered (on this or another account).") << Qt::endl;
            } else {
                err << QObject::tr("GitHub: failed to add key: %1").arg(errorMessage(result)) << Qt::endl;
                if (result.status == 401 || result.status == 403 || result.status == 404) {
                    err << QObject::tr("Hint: the token needs the \"write:public_key\" scope (classic) or "
                                       "\"Git SSH keys: write\" permission (fine-grained).")
                        << Qt::endl;
                }
                ++failures;
            }
        }
    }

    if (toGitLab) {
        auto tokenEntry = findEntry(database, parser->value(GitLabOption), err);
        if (!tokenEntry) {
            ++failures;
        } else {
            QString base = parser->value(GitLabUrlOption);
            if (base.isEmpty()) {
                base = tokenEntry->resolveMultiplePlaceholders(tokenEntry->url());
            }
            QUrl baseUrl(base.isEmpty() ? QString("https://gitlab.com") : base);
            if (!baseUrl.isValid() || baseUrl.host().isEmpty()) {
                err << QObject::tr("GitLab: invalid base URL %1.").arg(base) << Qt::endl;
                ++failures;
            } else {
                QUrl apiUrl = baseUrl;
                apiUrl.setPath(baseUrl.path().remove(QRegularExpression("/+$")) + "/api/v4/user/keys");
                apiUrl.setQuery(QString());
                auto token = tokenEntry->resolveMultiplePlaceholders(tokenEntry->password()).trimmed();
                auto result = postJson(apiUrl, {{"PRIVATE-TOKEN", token.toUtf8()}}, {{"title", title}, {"key", publicKey}});
                if (result.status == 201) {
                    out << QObject::tr("GitLab (%1): key \"%2\" added.").arg(baseUrl.host(), title) << Qt::endl;
                } else if (result.status == 400 && result.body.contains("already been taken")) {
                    out << QObject::tr("GitLab (%1): key is already registered.").arg(baseUrl.host()) << Qt::endl;
                } else {
                    err << QObject::tr("GitLab (%1): failed to add key: %2").arg(baseUrl.host(), errorMessage(result))
                        << Qt::endl;
                    if (result.status == 401 || result.status == 403) {
                        err << QObject::tr("Hint: the token needs the \"api\" scope.") << Qt::endl;
                    }
                    ++failures;
                }
            }
        }
    }

    if (toServer) {
        const QString target = parser->value(ServerOption);
        // The key is passed on stdin, so it never needs shell quoting. Works with POSIX login shells
        // (sh, bash, zsh). Adds a missing trailing newline before appending and skips duplicates.
        const QString remote = QStringLiteral(
            "umask 077; mkdir -p ~/.ssh && touch ~/.ssh/authorized_keys && read -r k && "
            "if grep -qxF \"$k\" ~/.ssh/authorized_keys; then echo 'deploy-key: key already present'; "
            "else { [ -s ~/.ssh/authorized_keys ] && [ -n \"$(tail -c1 ~/.ssh/authorized_keys)\" ] && echo; "
            "printf '%s\\n' \"$k\"; } >> ~/.ssh/authorized_keys && echo 'deploy-key: key added'; fi");

        QStringList sshArgs;
        if (parser->isSet(PortOption)) {
            sshArgs << "-p" << parser->value(PortOption);
        }
        sshArgs << target << remote;

        QProcess ssh;
        ssh.setProcessChannelMode(QProcess::ForwardedChannels);
        ssh.start("ssh", sshArgs);
        if (!ssh.waitForStarted()) {
            err << QObject::tr("Server: could not start ssh (is the OpenSSH client installed and on PATH?): %1")
                       .arg(ssh.errorString())
                << Qt::endl;
            ++failures;
        } else {
            ssh.write((publicKey + "\n").toUtf8());
            ssh.closeWriteChannel();
            ssh.waitForFinished(-1);
            if (ssh.exitStatus() != QProcess::NormalExit || ssh.exitCode() != 0) {
                err << QObject::tr("Server: ssh to %1 failed (exit code %2).").arg(target).arg(ssh.exitCode())
                    << Qt::endl;
                ++failures;
            }
        }
    }

    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
