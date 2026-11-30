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
        QCOMPARE(selector->count(), 16);
        QVERIFY(selector->findData(QStringLiteral("obv")) >= 0);
        QVERIFY(selector->findData(QStringLiteral("volume_sma")) >= 0);
        QVERIFY(selector->findData(QStringLiteral("mfi")) >= 0);
        QVERIFY(selector->findData(QStringLiteral("donchian_channel")) >= 0);
        QVERIFY(selector->findData(QStringLiteral("keltner_channel")) >= 0);
        for (const auto& id : {QStringLiteral("true_range"), QStringLiteral("atr"),
                               QStringLiteral("stddev"), QStringLiteral("bollinger_bands")})
            QVERIFY(selector->findData(id) >= 0);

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

    void editingAnActiveInstancePreservesIdentityAndIsolation() {
        oqt::app::TechnicalIndicatorPanel panel;
        auto* selector = panel.findChild<QComboBox*>(QStringLiteral("technicalIndicatorSelector"));
        auto* add = panel.findChild<QPushButton*>(QStringLiteral("addTechnicalIndicatorButton"));
        QVERIFY(selector && add);
        selector->setCurrentIndex(selector->findData(QStringLiteral("rsi")));
        auto* period = panel.findChild<QSpinBox*>(QStringLiteral("indicatorParameter_period"));
        QVERIFY(period);
        period->setValue(14);
        add->click();
        period->setValue(9);
        add->click();
        QCOMPARE(panel.instanceCount(), qsizetype(2));
        const auto before = panel.configurations();
        const QString firstId = before.at(0).instanceId;
        const QString secondId = before.at(1).instanceId;

        auto* edit = panel.findChild<QPushButton*>(QStringLiteral("editIndicator_%1").arg(firstId));
        QVERIFY(edit);
        edit->click();
        period = panel.findChild<QSpinBox*>(QStringLiteral("indicatorParameter_period"));
        QVERIFY(period);
        QCOMPARE(period->value(), 14);
        period->setValue(21);
        add->click();

        const auto after = panel.configurations();
        QCOMPARE(after.size(), 2);
        QCOMPARE(after.at(0).instanceId, firstId);
        QCOMPARE(after.at(0).parameters.value(QStringLiteral("period")).toInt(), 21);
        QCOMPARE(after.at(1).instanceId, secondId);
        QCOMPARE(after.at(1).parameters.value(QStringLiteral("period")).toInt(), 9);
    }

    void cancelEditDoesNotChangeConfiguration() {
        oqt::app::TechnicalIndicatorPanel panel;
        auto* add = panel.findChild<QPushButton*>(QStringLiteral("addTechnicalIndicatorButton"));
        QVERIFY(add);
        add->click();
        const auto before = panel.configurations();
        auto* edit = panel.findChild<QPushButton*>(
            QStringLiteral("editIndicator_%1").arg(before.first().instanceId));
        QVERIFY(edit);
        edit->click();
        auto* period = panel.findChild<QSpinBox*>(QStringLiteral("indicatorParameter_period"));
        QVERIFY(period);
        period->setValue(33);
        auto* cancel = panel.findChild<QPushButton*>(QStringLiteral("cancelIndicatorEditButton"));
        QVERIFY(cancel && !cancel->isHidden());
        cancel->click();
        QCOMPARE(panel.configurations().first().parameters.value(QStringLiteral("period")).toInt(), 20);
    }

    void paneVisibilityAndOrderFollowStableInstanceIds() {
        oqt::app::TechnicalIndicatorPanel panel;
        auto* selector = panel.findChild<QComboBox*>(QStringLiteral("technicalIndicatorSelector"));
        auto* add = panel.findChild<QPushButton*>(QStringLiteral("addTechnicalIndicatorButton"));
        QVERIFY(selector && add);
        selector->setCurrentIndex(selector->findData(QStringLiteral("rsi")));
        add->click();
        add->click();
        const auto configs = panel.configurations();
        const QString firstId = configs.at(0).instanceId;
        const QString secondId = configs.at(1).instanceId;
        QCOMPARE(panel.orderedInstanceIds(), QVector<QString>({firstId, secondId}));
        auto* visible = panel.findChild<QCheckBox*>(
            QStringLiteral("indicatorPaneVisible_%1").arg(firstId));
        QVERIFY(visible);
        visible->setChecked(false);
        QVERIFY(!panel.paneVisible(firstId));
        QVERIFY(panel.paneVisible(secondId));
        auto* moveDown = panel.findChild<QPushButton*>(
            QStringLiteral("moveIndicatorDown_%1").arg(firstId));
        QVERIFY(moveDown);
        moveDown->click();
        QCOMPARE(panel.orderedInstanceIds(), QVector<QString>({secondId, firstId}));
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
