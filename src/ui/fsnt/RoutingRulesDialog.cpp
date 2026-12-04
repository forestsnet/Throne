#include "include/ui/fsnt/RoutingRulesDialog.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

#include "include/configs/UserRules.hpp"
#include "include/database/SettingsRepo.h"
#include "include/database/entities/RouteProfile.h"
#include "include/global/Configs.hpp"
#include "include/ui/fsnt/FsntTheme.hpp"

namespace {
    // Поле на действие: заголовок, подпись и настройка, в которой лежит текст.
    QPlainTextEdit *makeRulesBox(QWidget *parent, QVBoxLayout *layout, const QString &title,
                                 const QString &hint, const QString &value,
                                 const QString &placeholder) {
        auto *caption = new QLabel(title, parent);
        caption->setObjectName("fsntSectionTitle");
        layout->addWidget(caption);

        auto *note = new QLabel(hint, parent);
        note->setObjectName("fsntDialogHint");
        note->setWordWrap(true);
        layout->addWidget(note);

        auto *box = new QPlainTextEdit(parent);
        box->setObjectName("fsntTextArea");
        box->setPlainText(value);
        box->setPlaceholderText(placeholder);
        box->setMinimumHeight(96);
        layout->addWidget(box);
        return box;
    }
} // namespace

FsntRoutingRulesDialog::FsntRoutingRulesDialog(QWidget *parent) : QDialog(parent) {
    setObjectName("fsntDialog");
    setWindowTitle(tr("My routing rules"));
    setModal(true);
    setMinimumWidth(520);
    // Своя высота, а не подсказка компоновки: у трёх переносимых подписей
    // heightForWidth считается по ширине, которой у них ещё нет, и диалог
    // открывался ниже своего содержимого — текст обрезался по нижнему краю.
    resize(560, 720);
    setStyleSheet(Fsnt::BuildStyleSheet());

    const auto &settings = Configs::dataManager->settingsRepo;

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 22, 24, 20);
    layout->setSpacing(8);

    auto *title = new QLabel(tr("My routing rules"), this);
    title->setObjectName("fsntDialogTitle");
    layout->addWidget(title);

    auto *intro = new QLabel(tr("One site or address per line. These lines win over the routing you "
                                "picked, so they are the way to carve an exception out of it: a bank "
                                "that refuses foreign addresses, a work network, one site that has to "
                                "go through the tunnel."), this);
    intro->setObjectName("fsntDialogHint");
    intro->setWordWrap(true);
    layout->addWidget(intro);

    layout->addSpacing(6);

    m_direct = makeRulesBox(this, layout, tr("Straight out, past the tunnel"),
                            tr("Your bank, government sites, the office network."),
                            settings->user_rules_direct,
                            QStringLiteral("bank.example\n10.0.0.0/8"));

    layout->addSpacing(6);

    m_proxy = makeRulesBox(this, layout, tr("Through the tunnel"),
                           tr("What stays blocked without it."),
                           settings->user_rules_proxy,
                           QStringLiteral("example.com\n*.example.org"));

    auto *format = new QLabel(tr("A name covers the site and everything under it. Paste a link and "
                                 "the name is taken out of it. To match differently, write the line "
                                 "as domain:exact.name, keyword:part or ip:10.0.0.0/8 — the same way "
                                 "the advanced editor does. Apps are chosen in the settings, by name "
                                 "or by path."), this);
    format->setObjectName("fsntDialogHint");
    format->setWordWrap(true);
    layout->addWidget(format);

    m_status = new QLabel(this);
    m_status->setObjectName("fsntDialogHint");
    m_status->setWordWrap(true);
    layout->addWidget(m_status);

    layout->addSpacing(4);

    auto *cancel = new QPushButton(tr("Cancel"), this);
    cancel->setObjectName("fsntGhost");
    cancel->setCursor(Qt::PointingHandCursor);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);

    auto *save = new QPushButton(tr("Save"), this);
    save->setObjectName("fsntPrimary");
    save->setCursor(Qt::PointingHandCursor);
    save->setDefault(true);
    connect(save, &QPushButton::clicked, this, &FsntRoutingRulesDialog::save);

    auto *buttons = new QHBoxLayout;
    buttons->addStretch();
    buttons->addWidget(cancel);
    buttons->addWidget(save);
    layout->addLayout(buttons);
}

QString FsntRoutingRulesDialog::collectProblems(QString *proxyText, QString *directText) const {
    QStringList problems;
    const auto check = [&problems](const QPlainTextEdit *box, const QString &where,
                                   const Configs::simpleAction action, QString *out) {
        const QString normalized = Configs::NormalizeUserRules(box->toPlainText());
        if (out != nullptr) *out = normalized;
        if (normalized.isEmpty()) return;

        const auto lines = normalized.split(QLatin1Char('\n'));
        for (qsizetype i = 0; i < lines.size(); ++i) {
            // Своя жалоба идёт первой: она про вид строки и человеку понятнее
            // разбора, который ждёт уже готовый префикс.
            QString problem = Configs::UserRuleProblem(lines[i]);
            if (problem.isEmpty()) {
                const auto issue = Configs::RouteProfile::CheckSimpleRule(lines[i]);
                if (issue.severity == Validation::Severity::Error) problem = issue.message;
            }
            if (problem.isEmpty()) continue;
            problems << tr("%1, line %2 (\"%3\"): %4")
                            .arg(where, QString::number(i + 1), lines[i], problem);
        }

        // Последнее слово за самим разбором: он соберёт правила ровно так, как
        // это сделает сборка конфига, и промолчавшая проверка строк ничего не
        // обещает про текст целиком.
        Configs::RouteProfile holder;
        if (const auto rejected = holder.UpdateSimpleRules(normalized, action, where); !rejected.isEmpty()) {
            for (const auto &line : rejected.split(QLatin1Char('\n'))) {
                if (!line.trimmed().isEmpty() && !problems.contains(line.trimmed())) problems << line.trimmed();
            }
        }
    };

    check(m_direct, tr("Straight out"), Configs::bypass, directText);
    check(m_proxy, tr("Through the tunnel"), Configs::proxy, proxyText);
    return problems.join(QLatin1Char('\n'));
}

void FsntRoutingRulesDialog::save() {
    QString proxyText;
    QString directText;
    if (const auto problems = collectProblems(&proxyText, &directText); !problems.isEmpty()) {
        m_status->setText(problems);
        return;
    }

    const auto &settings = Configs::dataManager->settingsRepo;
    // Приведённый текст, а не набранный: иначе человек сохранил бы «example.com»,
    // а в следующий раз увидел бы «suffix:example.com» и решил, что клиент
    // переписал за него. Пусть вид будет один и тот же с первого сохранения.
    const bool changed = settings->user_rules_proxy != proxyText || settings->user_rules_direct != directText;
    settings->user_rules_proxy = proxyText;
    settings->user_rules_direct = directText;
    if (changed) settings->Save();
    accept();
}
