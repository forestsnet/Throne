#pragma once

#include <QDialog>
#include <QIcon>
#include <QList>
#include <QMap>
#include <QString>
#include <QStringList>

#include "include/sys/AppInventory.hpp"

class FsntSwitch;
class QComboBox;
class QLineEdit;
class QListWidget;

namespace Configs { class RouteProfile; }

// Выбор приложений для проксирования поверх существующих правил по процессам.
// Механизм маршрутизации уже умеет processName:, диалог лишь избавляет от ручного ввода.
class DialogPerAppProxy : public QDialog {
    Q_OBJECT

public:
    explicit DialogPerAppProxy(QWidget *parent = nullptr);

private:
    enum Mode { None = 0, Proxy = 1, Direct = 2 };
    // По чему ядро узнаёт приложение. Имя переносимо и живёт после обновления,
    // но у svchost.exe его носят десятки служб. Полный путь точен и ломается,
    // как только программа переехала.
    enum Match { ByName = 0, ByPath = 1 };

    // Что уже выбрано, из настроек. Имя и путь надо различать: одна и та же
    // строка списка может быть задана любым из двух способов.
    struct StoredChoice {
        QMap<QString, int> byName;
        QMap<QString, int> byPath;
    };

    // Перечень машины собирает Sys::DiscoverApplications: он нужен и окну
    // выбора приложений, и автодополнению в редакторе правил.
    static QIcon iconFor(const Sys::DiscoveredApp &entry);

    void buildList(const StoredChoice &known);
    void applyFilter();
    void save();

    QList<Sys::DiscoveredApp> m_entries;
    QList<QComboBox *> m_modes;   // по переключателю на строку, в порядке m_entries
    QList<QComboBox *> m_matches; // чем опознавать приложение, в том же порядке
    QListWidget *m_list = nullptr;
    QLineEdit *m_filter = nullptr;
    FsntSwitch *m_showSystem = nullptr;
};
