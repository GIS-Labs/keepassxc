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

#ifndef KEEPASSXC_DEPLOYKEY_H
#define KEEPASSXC_DEPLOYKEY_H

#include "DatabaseCommand.h"

class Entry;

/**
 * GIS-Labs (GT-201 feature B): deploy the public key of an SSH key entry to
 * a server (authorized_keys, like ssh-copy-id), GitHub or GitLab.
 */
class DeployKey : public DatabaseCommand
{
public:
    DeployKey();

    int executeWithDatabase(QSharedPointer<Database> db, QSharedPointer<QCommandLineParser> parser) override;

    static QString publicKeyOfEntry(Entry* entry, QString& error);

    static const QCommandLineOption ServerOption;
    static const QCommandLineOption PortOption;
    static const QCommandLineOption GitHubOption;
    static const QCommandLineOption GitLabOption;
    static const QCommandLineOption GitLabUrlOption;
    static const QCommandLineOption TitleOption;
    static const QCommandLineOption PrintOption;
};

#endif // KEEPASSXC_DEPLOYKEY_H
