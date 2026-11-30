#include "app/TechnicalIndicatorPanel.h"

#include <QtTest>

class TechnicalIndicatorPanelTest final : public QObject {
    Q_OBJECT
private slots:
    void buildsRegistryDrivenParametersAndInstances() {
        oqt::app::TechnicalIndicatorPanel panel;
        int notifications = 0;
        panel.setConfigurationsChangedCallback(
            [&notifications](const auto&) { ++notifications; });

        auto* selector = panel.findChild<QComboBox*>(QStringLiteral("technicalIndicatorSelector"));
        auto* add = panel.findChild<QPushButton*>(QStringLiteral("addTechnicalIndicatorButton"));
        QVERIFY(selector && add);
        QCOMPARE(selector->count(), 7);

        selector->setCurrentIndex(selector->findData(QStringLiteral("rsi")));
        auto* period = panel.findChild<QSpinBox*>(QStringLiteral("indicatorParameter_period"));
        QVERIFY(period);
        QCOMPARE(period->value(), 14);
        period->setValue(9);
        add->click();

        QCOMPARE(panel.instanceCount(), qsizetype(1));
        auto configs = panel.configurations();
        QCOMPARE(configs.first().indicatorId, QStringLiteral("rsi"));
        QCOMPARE(configs.first().parameters.value(QStringLiteral("period")).toInt(), 9);
        QVERIFY(configs.first().enabled);

        auto* enabled = panel.findChild<QCheckBox*>();
        QVERIFY(enabled);
        enabled->setChecked(false);
        QCOMPARE(panel.configurations().first().enabled, false);

        selector->setCurrentIndex(selector->findData(QStringLiteral("macd")));
        auto* fast = panel.findChild<QSpinBox*>(QStringLiteral("indicatorParameter_fast_period"));
        auto* slow = panel.findChild<QSpinBox*>(QStringLiteral("indicatorParameter_slow_period"));
        auto* signal = panel.findChild<QSpinBox*>(QStringLiteral("indicatorParameter_signal_period"));
        QVERIFY(fast && slow && signal);
        QCOMPARE(fast->value(), 12);
        QCOMPARE(slow->value(), 26);
        QCOMPARE(signal->value(), 9);
        add->click();
        QCOMPARE(panel.instanceCount(), qsizetype(2));
        QCOMPARE(panel.configurations().last().indicatorId, QStringLiteral("macd"));
        QCOMPARE(notifications, 3);
    }

    void removeDeletesOnlySelectedInstance() {
        oqt::app::TechnicalIndicatorPanel panel;
        auto* add = panel.findChild<QPushButton*>(QStringLiteral("addTechnicalIndicatorButton"));
        QVERIFY(add);
        add->click();
        add->click();
        QCOMPARE(panel.instanceCount(), qsizetype(2));
        const auto firstId = panel.configurations().first().instanceId;
        const auto secondId = panel.configurations().last().instanceId;
        const auto removes = panel.findChildren<QPushButton*>();
        QPushButton* removeButton = nullptr;
        for (auto* button : removes)
            if (button->text() == QStringLiteral("Remove")) { removeButton = button; break; }
        QVERIFY(removeButton);
        removeButton->click();
        QCOMPARE(panel.instanceCount(), qsizetype(1));
        QCOMPARE(panel.configurations().first().instanceId, secondId);
        QVERIFY(panel.configurations().first().instanceId != firstId);
    }
};

QTEST_MAIN(TechnicalIndicatorPanelTest)
#include "tst_technical_indicator_panel.moc"
