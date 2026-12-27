#pragma once
#include <QString>
#include <functional>
#include <atomic>

namespace Archives {
inline bool isMember(const QString& path) { return path.startsWith("archive:"); }
bool isContainer(const QString& path);
QString container(const QString& path);
using Visitor = std::function<void(const QString&, const QString&, qint64)>;
bool scan(const QString& file, const std::atomic_bool& cancelled, const Visitor& visit);
QByteArray read(const QString& member);
}
