#include "CacheManager.h"
#include <QStandardPaths>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QBuffer>
#include <QDebug>

// Получение единственного экземпляра класса (Singleton pattern)
CacheManager& CacheManager::instance()
{
    static CacheManager instance;
    return instance;
}

// Конструктор - загружаем кэш при создании объекта
CacheManager::CacheManager(QObject* parent) : QObject(parent)
{
    loadCache();
}

// Сохранение всего кэша в файл
void CacheManager::saveCache()
{
    QJsonObject rootObject;
    rootObject["version"] = "1.0";
    rootObject["server_ip"] = m_serverIp;
    rootObject["last_username"] = m_lastUsername;

    // Сохраняем изображения
    QJsonObject imagesObject;
    for (auto it = m_deviceImages.constBegin(); it != m_deviceImages.constEnd(); ++it) {
        if (!it.value().isNull()) {
            QByteArray imageData;
            QBuffer buffer(&imageData);
            buffer.open(QIODevice::WriteOnly);
            it.value().save(&buffer, "PNG");
            imagesObject[it.key()] = QString::fromUtf8(imageData.toBase64());
        }
    }
    rootObject["device_images"] = imagesObject;

    // ✅ ВАЖНО: Сохраняем устройства тоже!
    QJsonArray devicesArray;
    for (const Device& device : m_cachedDevices) {
        QJsonObject deviceObj;
        deviceObj["ID"] = device.instanceNumber; // поменял местами специально
        deviceObj["instanceNumber"] = device.id;// из-за путаницы с сервером!!
        deviceObj["objectName"] = device.objectName;
        deviceObj["objectType"] = device.objectType;
        deviceObj["isSensor"] = device.isSensor;
        deviceObj["isZone"] = device.isZone;
        deviceObj["status"] = device.status;
        deviceObj["isOnPlan"] = device.isOnPlan;
        deviceObj["positionModified"] = device.positionModified;

        QJsonObject positionObj;
        positionObj["x"] = device.planPosition.x();
        positionObj["y"] = device.planPosition.y();
        deviceObj["planPosition"] = positionObj;

        devicesArray.append(deviceObj);
    }
    rootObject["plan_devices"] = devicesArray;

    // Сохраняем в файл
    QString cachePath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(cachePath);
    QFile cacheFile(cachePath + "/device_images_cache.json");

    if (cacheFile.open(QIODevice::WriteOnly)) {
        QJsonDocument doc(rootObject);
        cacheFile.write(doc.toJson());
        cacheFile.close();
        qDebug() << "💾 FULL Cache saved - IP:" << m_serverIp
                 << "Username:" << m_lastUsername
                 << "Devices:" << m_cachedDevices.size();
    }
}


// Загрузка кэша из файла
void CacheManager::loadCache()
{
    QString cachePath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QString cacheFilePath = cachePath + "/device_images_cache.json";

    qDebug() << "🔄 CacheManager::loadCache() - начало загрузки";

    if (!QFile::exists(cacheFilePath)) {
        qDebug() << "❌ Файл кэша не существует, выходим";
        return;
    }

    QFile cacheFile(cacheFilePath);
    if (!cacheFile.open(QIODevice::ReadOnly)) {
        qDebug() << "❌ Не удалось открыть файл кэша для чтения";
        return;
    }

    QByteArray data = cacheFile.readAll();
    cacheFile.close();

    if (data.isEmpty()) {
        qDebug() << "❌ Файл кэша пустой";
        return;
    }

    QJsonDocument doc = QJsonDocument::fromJson(data);
    if (doc.isNull()) {
        qDebug() << "❌ Некорректный JSON в кэше";
        return;
    }

    if (!doc.isObject()) {
        qDebug() << "❌ Кэш не является JSON объектом";
        return;
    }

    QJsonObject rootObject = doc.object();
    // Загружаем IP
    if (rootObject.contains("server_ip") && rootObject["server_ip"].isString()) {
        m_serverIp = rootObject["server_ip"].toString();
        qDebug() << "🌐 Загружен server_ip:" << m_serverIp;
    } else {
        qDebug() << "❌ server_ip не найден или не строка";
    }

    // Загружаем имя пользователя
    if (rootObject.contains("last_username") && rootObject["last_username"].isString()) {
        m_lastUsername = rootObject["last_username"].toString();
        qDebug() << "👤 Загружен last_username:" << m_lastUsername;
    } else {
        qDebug() << "❌ last_username не найден или не строка";
    }

    // Загружаем изображения устройств
    if (rootObject.contains("device_images") && rootObject["device_images"].isObject()) {
        QJsonObject imagesObject = rootObject["device_images"].toObject();
        int imagesLoaded = 0;
        for (auto it = imagesObject.constBegin(); it != imagesObject.constEnd(); ++it) {
            if (it.value().isString()) {
                QByteArray imageData = QByteArray::fromBase64(it.value().toString().toUtf8());
                QPixmap pixmap;
                if (pixmap.loadFromData(imageData) && !pixmap.isNull()) {
                    m_deviceImages[it.key()] = pixmap;
                    imagesLoaded++;
                }
            }
        }
    } else {
        qDebug() << "❌ device_images не найден или не объект";
    }

    // Загружаем устройства из кэша
    if (rootObject.contains("plan_devices") && rootObject["plan_devices"].isArray()) {
        QJsonArray devicesArray = rootObject["plan_devices"].toArray();
        m_cachedDevices.clear();

        qDebug() << "📋 Найдено устройств в кэше:" << devicesArray.size();

        int devicesLoaded = 0;
        for (const QJsonValue& value : devicesArray) {
            if (value.isObject()) {
                QJsonObject deviceObj = value.toObject();
                Device device;

                // Загружаем основные поля
                if (deviceObj.contains("id") && deviceObj["id"].isString()) {
                    device.id = deviceObj["id"].toString();
                } else {
                    qDebug() << "⚠️ Пропущено устройство без ID";
                    continue;
                }

                device.instanceNumber = deviceObj.value("instanceNumber").toString();
                device.objectName = deviceObj.value("objectName").toString();
                device.objectType = deviceObj.value("objectType").toString();
                device.isSensor = deviceObj.value("isSensor").toBool();
                device.isZone = deviceObj.value("isZone").toBool();
                device.status = deviceObj.value("status").toString();
                device.isOnPlan = deviceObj.value("isOnPlan").toBool(true); // по умолчанию true - почему?????
                device.positionModified = deviceObj.value("positionModified").toBool();

                // Загружаем координаты
                if (deviceObj.contains("planPosition") && deviceObj["planPosition"].isObject()) {
                    QJsonObject positionObj = deviceObj["planPosition"].toObject();
                    device.planPosition = QPointF(
                        positionObj.value("x").toDouble(),
                        positionObj.value("y").toDouble()
                        );
                } else {
                    device.planPosition = QPointF(); // пустая позиция
                }

                m_cachedDevices.append(device);
                devicesLoaded++;

                qDebug() << "  📍 Устройство:" << device.id << "позиция:" << device.planPosition;
            }
        }
    } else {
        qDebug() << "❌ plan_devices не найден или не массив";
    }
}


//==================================Сохранение изображения для типа устройства==============================
void CacheManager::saveDeviceImage(const QString& deviceType, const QPixmap& image)
{
    qDebug() << "💾 saveDeviceImage called for:" << deviceType;
    if (!image.isNull()) {
        m_deviceImages[deviceType] = image;  // Сохраняем в памяти
        saveCache();                         // Сохраняем в файл
    }
}

// Получение изображения для типа устройства===========================================метод-обёртка!?
QPixmap CacheManager::getDeviceImage(const QString& deviceType) const
{
    return m_deviceImages.value(deviceType, QPixmap());  // Возвращаем изображение или пустой QPixmap
}

// Проверка наличия изображения для типа устройства===================================метод-обёртка!?
bool CacheManager::hasDeviceImage(const QString& deviceType) const
{
    return m_deviceImages.contains(deviceType) && !m_deviceImages[deviceType].isNull();
}

///////////////////////////////////////////////ip адрес
void CacheManager::saveServerIp(const QString& ip)
{
    qDebug() << "💾 saveServerIp called:" << ip;
    if (ip != m_serverIp) {
        m_serverIp = ip;
        saveCache(); // Сохраняем изменения в файл
    }
}

QString CacheManager::getServerIp() const
{
    return m_serverIp;
}

//////////////////////////////////////////////////////// имя пользователя
void CacheManager::saveLastUsername(const QString& username)
{
    qDebug() << "💾 saveLastUsername called:" << username;
    if (username != m_lastUsername) {
        m_lastUsername = username;
        saveCache(); // Сохраняем изменения в файл
    }
}

QString CacheManager::getLastUsername() const //===================================метод-обёртка!?
{
    return m_lastUsername;
}

bool CacheManager::hasLastUsername() const //===================================метод-обёртка!?
{
    return !m_lastUsername.isEmpty();
}

//============================== Сохранение устройств в кэш=====================================
void CacheManager::saveDevicesToCache(const QList<Device>& devices)
{
    m_cachedDevices = devices;

    // ✅ ЗАГРУЖАЕМ СУЩЕСТВУЮЩИЙ КЭШ, А НЕ ПЕРЕЗАПИСЫВАЕМ!
    QString cachePath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QString cacheFilePath = cachePath + "/device_images_cache.json";

    QJsonObject rootObject;

    // Если файл существует - загружаем его
    if (QFile::exists(cacheFilePath)) {
        QFile existingFile(cacheFilePath);
        if (existingFile.open(QIODevice::ReadOnly)) {
            QByteArray data = existingFile.readAll();
            QJsonDocument doc = QJsonDocument::fromJson(data);
            if (doc.isObject()) {
                rootObject = doc.object();
            }
            existingFile.close();
        }
    }

    // ✅ СОХРАНЯЕМ УСТРОЙСТВА В СУЩЕСТВУЮЩИЙ JSON
    QJsonArray devicesArray;
    for (const Device& device : devices) {
        //   тут дубляж кода================================================================================!!!
        QJsonObject deviceObj;
        deviceObj["ID"] = device.instanceNumber; // поменял местами специально
        deviceObj["instanceNumber"] = device.id;// из-за путаницы с сервером!!
        deviceObj["objectName"] = device.objectName;
        deviceObj["objectType"] = device.objectType;
        deviceObj["isSensor"] = device.isSensor;
        deviceObj["isZone"] = device.isZone;
        deviceObj["status"] = device.status;
        deviceObj["isOnPlan"] = device.isOnPlan;
        deviceObj["positionModified"] = device.positionModified;

        QJsonObject positionObj;
        positionObj["x"] = device.planPosition.x();
        positionObj["y"] = device.planPosition.y();
        deviceObj["planPosition"] = positionObj;
        devicesArray.append(deviceObj);
    }

    // ✅ ДОБАВЛЯЕМ УСТРОЙСТВА К СУЩЕСТВУЮЩИМ ДАННЫМ
    rootObject["plan_devices"] = devicesArray;

    // Сохраняем обновленный кэш
    QFile cacheFile(cacheFilePath);
    if (cacheFile.open(QIODevice::WriteOnly)) {
        QJsonDocument doc(rootObject);
        cacheFile.write(doc.toJson());
        cacheFile.close();
        qDebug() << "💾 Устройства сохранены в кэш:" << devices.size() << "устройств";
    }
}

// Загрузка устройств из кэша
QList<Device> CacheManager::loadDevicesFromCache() const
{
    return m_cachedDevices; // ← ✅ ВОЗВРАЩАЕМ ИЗ ПАМЯТИ

    QList<Device> devices;

    QString cachePath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QFile cacheFile(cachePath + "/device_images_cache.json");

    if (!cacheFile.exists()) return devices;

    if (cacheFile.open(QIODevice::ReadOnly)) {
        QByteArray data = cacheFile.readAll();
        QJsonDocument doc = QJsonDocument::fromJson(data);

        if (doc.isObject()) {
            QJsonObject rootObject = doc.object();

            if (rootObject.contains("plan_devices") && rootObject["plan_devices"].isArray()) {
                QJsonArray devicesArray = rootObject["plan_devices"].toArray();

                for (const QJsonValue& value : devicesArray) {
                    if (value.isObject()) {
                        QJsonObject deviceObj = value.toObject();
                        Device device;

                        device.id = deviceObj["ID"].toString();
                        device.instanceNumber = deviceObj["instanceNumber"].toString();
                        device.objectName = deviceObj["objectName"].toString();
                        device.objectType = deviceObj["objectType"].toString();
                        device.isSensor = deviceObj["isSensor"].toBool();
                        device.isZone = deviceObj["isZone"].toBool();
                        device.status = deviceObj["status"].toString();
                        device.isOnPlan = deviceObj["isOnPlan"].toBool();
                        device.positionModified = deviceObj["positionModified"].toBool();

                        // Загружаем координаты
                        if (deviceObj.contains("planPosition") && deviceObj["planPosition"].isObject()) {
                            QJsonObject positionObj = deviceObj["planPosition"].toObject();
                            device.planPosition = QPointF(
                                positionObj["x"].toDouble(),
                                positionObj["y"].toDouble()
                                );
                        }
                    }
                }
            }
        }
        cacheFile.close();
    }
    qDebug() << "Devices cache loaded:" << devices.size() << "devices";
    return devices;
}

// Очистка кэша устройств=====================================================когда это вызывается?
void CacheManager::clearDevicesCache()
{
    QString cachePath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QFile cacheFile(cachePath + "/device_images_cache.json");

    if (cacheFile.open(QIODevice::ReadWrite)) {
        QByteArray data = cacheFile.readAll();
        QJsonDocument doc = QJsonDocument::fromJson(data);
        QJsonObject rootObject = doc.isObject() ? doc.object() : QJsonObject();

        rootObject.remove("plan_devices");

        cacheFile.resize(0);
        QJsonDocument newDoc(rootObject);
        cacheFile.write(newDoc.toJson());
        cacheFile.close();

        qDebug() << "Devices cache cleared";
    }
}
