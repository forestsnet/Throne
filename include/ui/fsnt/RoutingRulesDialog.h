#pragma once

#include <QDialog>

class QLabel;
class QPlainTextEdit;

// Свои правила маршрутизации для простого интерфейса.
//
// Редактор расширенного режима — конструктор: тип совпадения, список адресов,
// исходящий тег, набор правил. Здесь нужен ответ на один вопрос: что ходит
// через VPN, а что напрямую. Поэтому два поля по строке на адрес, префиксы
// дописываются сами, а проверка говорит про конкретную строку.
//
// Правила лежат в настройках, не в профиле маршрутов: пресет пересобирается
// при каждом выборе, и правила из профиля пропадали бы вместе с ним.
class FsntRoutingRulesDialog : public QDialog {
    Q_OBJECT

public:
    explicit FsntRoutingRulesDialog(QWidget *parent = nullptr);

private:
    void save();
    // Разбирает оба поля, приводит строки к виду разбора и собирает жалобы.
    // Непустой ответ означает, что сохранять нечего.
    QString collectProblems(QString *proxyText, QString *directText) const;

    QPlainTextEdit *m_proxy = nullptr;
    QPlainTextEdit *m_direct = nullptr;
    QLabel *m_status = nullptr;
};
