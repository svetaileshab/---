#ifndef CACHEMANAGER_H
#define CACHEMANAGER_H

#include "SibxAnalyzer.h"

#include <QObject>
#include <QString>
#include <QPixmap>
#include <QMap>

class CacheManager : public QObject
{
    Q_OBJECT

public:
    static CacheManager& instance();

    // Device images methods
    void saveDeviceImage(const QString& deviceType, const QPixmap& image);
    QPixmap getDeviceImage(const QString& deviceType) const;
    bool hasDeviceImage(const QString& deviceType) const;

    void saveServerIp(const QString& ip);
    QString getServerIp() const;

    void saveLastUsername(const QString& username);
    QString getLastUsername() const;
    bool hasLastUsername() const;

    // === МЕТОДЫ ДЛЯ РАБОТЫ С УСТРОЙСТВАМИ НА ПЛАНЕ ===
    void saveDevicesToCache(const QList<Device>& devices);
    QList<Device> loadDevicesFromCache() const;
    void clearDevicesCache();

    // Cache operations
    void saveCache();
    void loadCache();



private:
    CacheManager(QObject* parent = nullptr);

    QMap<QString, QPixmap> m_deviceImages;
    QString m_serverIp;
    QString m_lastUsername;
    QList<Device> m_cachedDevices;// ✅ НОВОЕ ПОЛЕ для хранения устройств в памяти
};

#endif // CACHEMANAGER_H
