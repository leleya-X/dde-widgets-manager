// SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "plugininstaller.h"

#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>

#include <algorithm>

namespace {

bool isZipArchive(const QString &path)
{
    return path.endsWith(QLatin1String(".zip"), Qt::CaseInsensitive);
}

bool isTarArchive(const QString &path)
{
    static const QStringList suffixes = {
        QStringLiteral(".tar"),
        QStringLiteral(".tar.gz"),
        QStringLiteral(".tgz"),
        QStringLiteral(".tar.bz2"),
        QStringLiteral(".tbz2"),
        QStringLiteral(".tar.xz"),
        QStringLiteral(".txz"),
    };
    for (const QString &suffix : suffixes) {
        if (path.endsWith(suffix, Qt::CaseInsensitive))
            return true;
    }
    return false;
}

bool isArchive(const QString &path)
{
    return isZipArchive(path) || isTarArchive(path);
}

QString conciseMessage(const QString &text)
{
    const QString trimmed = text.trimmed();
    return trimmed.size() > 400 ? trimmed.left(400) + QStringLiteral("…") : trimmed;
}

bool runProcess(const QString &program,
                const QStringList &arguments,
                QByteArray *standardOutput,
                QString *standardError)
{
    QProcess process;
    process.setProcessChannelMode(QProcess::SeparateChannels);
    process.start(program, arguments);
    if (!process.waitForStarted(5000)) {
        if (standardError)
            *standardError = process.errorString();
        return false;
    }
    if (!process.waitForFinished(60000)) {
        process.kill();
        process.waitForFinished(2000);
        if (standardError)
            *standardError = QStringLiteral("命令超时：%1").arg(program);
        return false;
    }
    if (standardOutput)
        *standardOutput = process.readAllStandardOutput();
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        if (standardError)
            *standardError = QString::fromLocal8Bit(process.readAllStandardError());
        return false;
    }
    return true;
}

bool listArchiveEntries(const QString &archive, QStringList *entries, QString *error)
{
    QByteArray output;
    QString firstError;
    QStringList attempts;

    if (isZipArchive(archive)) {
        if (runProcess(QStringLiteral("unzip"),
                       {QStringLiteral("-Z1"), archive}, &output, &firstError)) {
            entries->clear();
            const QList<QByteArray> lines = output.split('\n');
            for (const QByteArray &line : lines) {
                const QString name = QString::fromLocal8Bit(line).trimmed();
                if (!name.isEmpty())
                    entries->append(name);
            }
            return true;
        }
        attempts << QStringLiteral("unzip -Z1");
        if (runProcess(QStringLiteral("bsdtar"),
                       {QStringLiteral("-tf"), archive}, &output, &firstError)) {
            entries->clear();
            const QList<QByteArray> lines = output.split('\n');
            for (const QByteArray &line : lines) {
                const QString name = QString::fromLocal8Bit(line).trimmed();
                if (!name.isEmpty())
                    entries->append(name);
            }
            return true;
        }
        attempts << QStringLiteral("bsdtar -tf");
    } else {
        if (runProcess(QStringLiteral("tar"),
                       {QStringLiteral("-tf"), archive}, &output, &firstError)) {
            entries->clear();
            const QList<QByteArray> lines = output.split('\n');
            for (const QByteArray &line : lines) {
                const QString name = QString::fromLocal8Bit(line).trimmed();
                if (!name.isEmpty())
                    entries->append(name);
            }
            return true;
        }
        attempts << QStringLiteral("tar -tf");
        if (runProcess(QStringLiteral("bsdtar"),
                       {QStringLiteral("-tf"), archive}, &output, &firstError)) {
            entries->clear();
            const QList<QByteArray> lines = output.split('\n');
            for (const QByteArray &line : lines) {
                const QString name = QString::fromLocal8Bit(line).trimmed();
                if (!name.isEmpty())
                    entries->append(name);
            }
            return true;
        }
        attempts << QStringLiteral("bsdtar -tf");
    }

    if (error) {
        *error = QStringLiteral("无法读取插件压缩包（尝试了 %1）%2")
                .arg(attempts.join(QStringLiteral("、")),
                     firstError.isEmpty() ? QString() : QStringLiteral("：") + conciseMessage(firstError));
    }
    return false;
}

bool archiveEntriesSafe(const QStringList &entries)
{
    for (const QString &raw : entries) {
        QString entry = raw;
        if (entry.startsWith(QLatin1Char('/')))
            return false;
        const QStringList parts = entry.split(QLatin1Char('/'));
        if (parts.contains(QStringLiteral("..")))
            return false;
    }
    return true;
}

bool extractArchive(const QString &archive, const QString &destination, QString *error)
{
    QStringList entries;
    if (!listArchiveEntries(archive, &entries, error))
        return false;
    if (!archiveEntriesSafe(entries)) {
        if (error)
            *error = QStringLiteral("插件包包含不安全的绝对路径或 .. 路径");
        return false;
    }

    QString firstError;
    const QString firstProgram = isZipArchive(archive) ? QStringLiteral("unzip") : QStringLiteral("tar");
    const QStringList firstArgs = isZipArchive(archive)
            ? QStringList{QStringLiteral("-q"), QStringLiteral("-o"), archive,
                          QStringLiteral("-d"), destination}
            : QStringList{QStringLiteral("-xf"), archive, QStringLiteral("-C"), destination};
    if (runProcess(firstProgram, firstArgs, nullptr, &firstError))
        return true;

    if (runProcess(QStringLiteral("bsdtar"),
                   {QStringLiteral("-xf"), archive, QStringLiteral("-C"), destination},
                   nullptr, &firstError))
        return true;

    if (error)
        *error = QStringLiteral("解压插件包失败：%1").arg(conciseMessage(firstError));
    return false;
}

bool validPluginId(const QString &id)
{
    if (id.isEmpty() || id == QStringLiteral(".") || id == QStringLiteral(".."))
        return false;
    if (id.contains(QLatin1Char('/')) || id.contains(QLatin1Char('\\')))
        return false;
    if (QDir::cleanPath(id) != id)
        return false;
    if (id.startsWith(QLatin1String("org.deepin.ds."))
            || id.startsWith(QLatin1String("org.deepin.dde.")))
        return false;
    return true;
}

bool validatePluginDir(const QString &dir, PluginComponent *component, QString *error)
{
    const QString absoluteDir = QDir(dir).absolutePath();
    QFile file(QDir(absoluteDir).absoluteFilePath(QStringLiteral("metadata.json")));
    if (!file.open(QIODevice::ReadOnly)) {
        if (error)
            *error = QStringLiteral("找不到可读取的 metadata.json");
        return false;
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        if (error)
            *error = QStringLiteral("metadata.json 不是合法的 JSON：%1").arg(parseError.errorString());
        return false;
    }

    const QJsonObject plugin = document.object().value(QStringLiteral("Plugin")).toObject();
    const QStringList requiredKeys = {
        QStringLiteral("Version"),
        QStringLiteral("Id"),
        QStringLiteral("Url"),
        QStringLiteral("ContainmentType"),
    };
    for (const QString &key : requiredKeys) {
        const QJsonValue value = plugin.value(key);
        if (!value.isString() || value.toString().trimmed().isEmpty()) {
            if (error)
                *error = QStringLiteral("metadata.json 的 Plugin 缺少字段“%1”").arg(key);
            return false;
        }
    }

    const QString id = plugin.value(QStringLiteral("Id")).toString();
    if (!validPluginId(id)) {
        if (error)
            *error = QStringLiteral("Plugin.Id 不合法（不能使用系统 ID 前缀或路径字符）：%1").arg(id);
        return false;
    }

    if (plugin.value(QStringLiteral("ContainmentType")).toString() != QLatin1String("Panel")
            || !plugin.value(QStringLiteral("Parent")).toString().isEmpty()) {
        if (error)
            *error = QStringLiteral("只支持根级 Panel 桌面小组件插件");
        return false;
    }

    const QString category = plugin.value(QStringLiteral("Category")).toString().trimmed();
    if (category.compare(QStringLiteral("DDE"), Qt::CaseInsensitive) == 0) {
        if (error)
            *error = QStringLiteral("插件 Category 不能是 DDE，否则会被 dde-shell 自动加载；请改用 DesktopWidget");
        return false;
    }

    const QString url = plugin.value(QStringLiteral("Url")).toString();
    const QFileInfo pluginDirInfo(absoluteDir);
    const QFileInfo urlInfo(QDir(absoluteDir).absoluteFilePath(url));
    const QString canonicalPluginDir = pluginDirInfo.canonicalFilePath();
    const QString canonicalUrl = urlInfo.canonicalFilePath();
    if (canonicalPluginDir.isEmpty() || canonicalUrl.isEmpty() || !urlInfo.isFile()
            || !canonicalUrl.startsWith(canonicalPluginDir + QDir::separator())) {
        if (error)
            *error = QStringLiteral("Plugin.Url 指向的 QML 入口不存在或位于插件目录之外：%1").arg(url);
        return false;
    }

    // 可选的标准配置描述（DTK DSettings JSON）
    const QString settingsFile = QDir(absoluteDir).absoluteFilePath(QStringLiteral("settings.json"));
    if (QFileInfo::exists(settingsFile)) {
        QFile settings(settingsFile);
        if (!settings.open(QIODevice::ReadOnly)) {
            if (error)
                *error = QStringLiteral("settings.json 无法读取");
            return false;
        }
        QJsonParseError settingsError;
        const QJsonDocument settingsDoc = QJsonDocument::fromJson(settings.readAll(), &settingsError);
        if (settingsError.error != QJsonParseError::NoError || !settingsDoc.isObject()
                || !settingsDoc.object().value(QStringLiteral("groups")).isArray()
                || settingsDoc.object().value(QStringLiteral("groups")).toArray().isEmpty()) {
            if (error)
                *error = QStringLiteral("settings.json 不是合法的 DTK 设置描述");
            return false;
        }
    }

    component->id = id;
    component->version = plugin.value(QStringLiteral("Version")).toString();
    component->name = plugin.value(QStringLiteral("Name")).toString();
    component->url = url;
    component->sourceDir = absoluteDir;
    return true;
}

bool findPluginComponents(const QString &root, QList<PluginComponent> *components, QString *error)
{
    QStringList candidateDirs;
    QDirIterator it(root,
                    {QStringLiteral("metadata.json")},
                    QDir::Files | QDir::NoSymLinks,
                    QDirIterator::Subdirectories);
    while (it.hasNext())
        candidateDirs.append(QFileInfo(it.next()).absolutePath());
    candidateDirs.removeDuplicates();
    std::sort(candidateDirs.begin(), candidateDirs.end());

    if (candidateDirs.isEmpty()) {
        if (error)
            *error = QStringLiteral("插件包里找不到 metadata.json");
        return false;
    }

    QList<PluginComponent> valid;
    QString firstError;
    for (const QString &dir : candidateDirs) {
        PluginComponent candidate;
        QString candidateError;
        if (validatePluginDir(dir, &candidate, &candidateError)) {
            valid.append(candidate);
        } else if (firstError.isEmpty()) {
            firstError = candidateError;
        }
    }

    if (valid.isEmpty()) {
        if (error)
            *error = firstError.isEmpty() ? QStringLiteral("插件包里没有有效的 dde-shell 插件") : firstError;
        return false;
    }

    // 同一 ID 在包里出现多份时，优先使用目录名与 Id 一致的那份。
    QList<PluginComponent> unique;
    for (const PluginComponent &candidate : valid) {
        bool duplicate = false;
        for (PluginComponent &existing : unique) {
            if (existing.id != candidate.id)
                continue;
            duplicate = true;
            if (QFileInfo(candidate.sourceDir).fileName() == candidate.id
                    && QFileInfo(existing.sourceDir).fileName() != existing.id) {
                existing = candidate;
            }
            break;
        }
        if (!duplicate)
            unique.append(candidate);
    }
    std::sort(unique.begin(), unique.end(), [](const PluginComponent &a, const PluginComponent &b) {
        return a.id < b.id;
    });
    *components = unique;
    return true;
}

bool copyDirectoryContents(const QString &source, const QString &target, QString *error)
{
    const QDir sourceDir(source);
    const QFileInfoList entries = sourceDir.entryInfoList(
                QDir::NoDotAndDotDot | QDir::AllEntries, QDir::Name);
    for (const QFileInfo &entry : entries) {
        const QString destination = QDir(target).absoluteFilePath(entry.fileName());
        if (entry.isSymLink()) {
            if (error)
                *error = QStringLiteral("插件包含不支持的符号链接：%1").arg(entry.fileName());
            return false;
        }
        if (entry.isDir()) {
            if (!QDir().mkpath(destination)) {
                if (error)
                    *error = QStringLiteral("无法创建目录：%1").arg(destination);
                return false;
            }
            if (!copyDirectoryContents(entry.absoluteFilePath(), destination, error))
                return false;
        } else if (entry.isFile()) {
            if (QFile::exists(destination) && !QFile::remove(destination)) {
                if (error)
                    *error = QStringLiteral("无法覆盖文件：%1").arg(destination);
                return false;
            }
            if (!QFile::copy(entry.absoluteFilePath(), destination)) {
                if (error)
                    *error = QStringLiteral("无法复制文件：%1").arg(entry.fileName());
                return false;
            }
            // 让 QML 缓存看到更新，即使升级包的原始 mtime 早于已安装版本
            QFile timeFile(destination);
            if (timeFile.open(QIODevice::ReadWrite))
                timeFile.setFileTime(QDateTime::currentDateTime(), QFileDevice::FileModificationTime);
        }
    }
    return true;
}

bool installComponent(const PluginComponent &component, bool overwrite, QString *error)
{
    if (component.id.isEmpty() || component.sourceDir.isEmpty()) {
        if (error)
            *error = QStringLiteral("插件信息不完整");
        return false;
    }

    const QString sourceDir = QFileInfo(component.sourceDir).canonicalFilePath();
    if (sourceDir.isEmpty()) {
        if (error)
            *error = QStringLiteral("找不到插件源目录");
        return false;
    }

    const QString target = PluginInstaller::targetDir(component.id);
    const QFileInfo targetInfo(target);
    const QString targetCanonical = targetInfo.canonicalFilePath();
    if (targetInfo.exists()) {
        if (!targetCanonical.isEmpty()
                && (sourceDir == targetCanonical
                    || sourceDir.startsWith(targetCanonical + QDir::separator()))) {
            if (sourceDir == targetCanonical)
                return true;
            if (error)
                *error = QStringLiteral("不能从已安装插件目录内部安装");
            return false;
        }
        if (!overwrite) {
            if (error)
                *error = QStringLiteral("已存在同 ID 的插件，未确认覆盖");
            return false;
        }
        if (!QDir(target).removeRecursively()) {
            if (error)
                *error = QStringLiteral("无法移除旧插件目录：%1").arg(target);
            return false;
        }
    }

    if (!QDir().mkpath(target)) {
        if (error)
            *error = QStringLiteral("无法创建插件目录：%1").arg(target);
        return false;
    }
    if (!copyDirectoryContents(component.sourceDir, target, error)) {
        QDir(target).removeRecursively();
        return false;
    }
    return true;
}

QString packageNameForPath(const QString &selectedPath)
{
    QString name = QFileInfo(selectedPath).fileName();
    static const QStringList suffixes = {
        QStringLiteral(".tar.gz"),
        QStringLiteral(".tgz"),
        QStringLiteral(".tar.bz2"),
        QStringLiteral(".tbz2"),
        QStringLiteral(".tar.xz"),
        QStringLiteral(".txz"),
        QStringLiteral(".tar"),
        QStringLiteral(".zip"),
    };
    for (const QString &suffix : suffixes) {
        if (name.endsWith(suffix, Qt::CaseInsensitive)) {
            name.chop(suffix.size());
            break;
        }
    }
    return name.isEmpty() ? QStringLiteral("组件包") : name;
}

} // namespace

QString PluginInstaller::userPluginRoot()
{
    QString dataDir = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    if (dataDir.isEmpty())
        dataDir = QDir::homePath() + QStringLiteral("/.local/share");
    return QDir(dataDir).absoluteFilePath(QStringLiteral("dde-shell"));
}

QString PluginInstaller::targetDir(const QString &pluginId)
{
    return QDir(userPluginRoot()).absoluteFilePath(pluginId);
}

bool PluginInstaller::inspect(const QString &selectedPath,
                              PluginInstallPlan *plan,
                              QString *error)
{
    if (!plan) {
        if (error)
            *error = QStringLiteral("内部错误：插件信息为空");
        return false;
    }
    plan->components.clear();
    plan->packageName.clear();
    plan->tempOwner.reset();

    const QFileInfo selectedInfo(selectedPath);
    if (!selectedInfo.exists()) {
        if (error)
            *error = QStringLiteral("所选路径不存在：%1").arg(selectedPath);
        return false;
    }

    if (selectedInfo.isDir()) {
        if (QFileInfo(QDir(selectedInfo.absoluteFilePath())
                      .absoluteFilePath(QStringLiteral("metadata.json"))).isFile()) {
            PluginComponent component;
            if (!validatePluginDir(selectedInfo.absoluteFilePath(), &component, error))
                return false;
            plan->components = { component };
            return true;
        }
        QList<PluginComponent> components;
        if (!findPluginComponents(selectedInfo.absoluteFilePath(), &components, error))
            return false;
        plan->components = components;
        if (components.size() > 1)
            plan->packageName = selectedInfo.fileName();
        return true;
    }

    if (isArchive(selectedInfo.fileName())) {
        auto temp = std::make_shared<QTemporaryDir>();
        if (!temp->isValid()) {
            if (error)
                *error = QStringLiteral("无法创建临时解压目录");
            return false;
        }
        if (!extractArchive(selectedInfo.absoluteFilePath(), temp->path(), error))
            return false;
        QList<PluginComponent> components;
        if (!findPluginComponents(temp->path(), &components, error))
            return false;
        plan->components = components;
        plan->tempOwner = temp;
        if (components.size() > 1)
            plan->packageName = packageNameForPath(selectedInfo.absoluteFilePath());
        return true;
    }

    if (selectedInfo.fileName() == QLatin1String("metadata.json")
            || selectedInfo.suffix().compare(QLatin1String("json"), Qt::CaseInsensitive) == 0
            || selectedInfo.suffix().compare(QLatin1String("qml"), Qt::CaseInsensitive) == 0) {
        PluginComponent component;
        if (!validatePluginDir(selectedInfo.absolutePath(), &component, error))
            return false;
        plan->components = { component };
        return true;
    }

    if (error)
        *error = QStringLiteral("不支持的文件类型。请选择标准插件包（.tar.gz/.tgz/.tar/.zip）或插件目录里的 metadata.json/main.qml");
    return false;
}

bool PluginInstaller::install(const PluginInstallPlan &plan, bool overwrite, QString *error)
{
    if (plan.components.isEmpty()) {
        if (error)
            *error = QStringLiteral("插件信息不完整");
        return false;
    }
    for (const PluginComponent &component : plan.components) {
        if (!installComponent(component, overwrite, error))
            return false;
    }
    return true;
}
