#include "core/Config.h"
#include "core/Cooldown.h"
#include "core/Pacer.h"

#include <QSignalSpy>
#include <QtTest>

using namespace orbi;

class TestPacerCooldown : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void pacer_aimdAndRateSubtraction()
    {
        qint64 fakeNow = 1000;
        Pacer pacer(500, 500, 8000, 5, 4.0, [&]() { return fakeNow; });

        QVERIFY(pacer.adaptive());
        // First request has zero delay
        QCOMPARE(pacer.delayBeforeNextMs(), 0);
        pacer.markRequestStart();

        // 300ms spent in request -> only 200ms remaining
        fakeNow += 300;
        QCOMPARE(pacer.delayBeforeNextMs(), 200);

        // 429 backs off multiplicatively (500 * 4 = 2000)
        pacer.onRateLimited();
        QCOMPARE(pacer.intervalMs(), 2000);

        // Another 429 hits ceiling (2000 * 4 = 8000)
        pacer.onRateLimited();
        QCOMPARE(pacer.intervalMs(), 8000);
        pacer.onRateLimited();
        QCOMPARE(pacer.intervalMs(), 8000);

        // 5 consecutive successes step down by floor/2 = 250ms
        for (int i = 0; i < 4; ++i) {
            pacer.onSuccess();
            QCOMPARE(pacer.intervalMs(), 8000);
        }
        pacer.onSuccess();
        QCOMPARE(pacer.intervalMs(), 7750);
    }

    void pacer_fixedNeverAdapts()
    {
        qint64 fakeNow = 0;
        Pacer fixed = Pacer::fixed(2000, [&]() { return fakeNow; });
        QVERIFY(!fixed.adaptive());
        fixed.onRateLimited();
        QCOMPARE(fixed.intervalMs(), 2000);
        for (int i = 0; i < 10; ++i) {
            fixed.onSuccess();
        }
        QCOMPARE(fixed.intervalMs(), 2000);
    }

    void cooldown_ticksAndOverrideAndCancel()
    {
        Cooldown cd(1); // clamped to MIN_COOLDOWN_SEC (5)
        QCOMPARE(cd.defaultSeconds(), config::kMinCooldownSec);
        cd.setTickIntervalMs(15);

        QSignalSpy tickSpy(&cd, &Cooldown::tick);
        QSignalSpy doneSpy(&cd, &Cooldown::finished);

        // Override with 3s without mutating defaultSeconds
        cd.start(3.0);
        QVERIFY(doneSpy.wait(500));
        QCOMPARE(cd.defaultSeconds(), config::kMinCooldownSec);
        QCOMPARE(doneSpy.takeFirst().at(0).toBool(), false);
        QCOMPARE(tickSpy.first().at(0).toInt(), 3);
        QCOMPARE(tickSpy.last().at(0).toInt(), 0);

        // Cancel early
        QSignalSpy cancelDoneSpy(&cd, &Cooldown::finished);
        cd.start(10.0);
        QVERIFY(cd.active());
        cd.cancel();
        QVERIFY(!cd.active());
        QCOMPARE(cancelDoneSpy.count(), 1);
        QCOMPARE(cancelDoneSpy.takeFirst().at(0).toBool(), true);
    }
};

QTEST_GUILESS_MAIN(TestPacerCooldown)
#include "test_pacer_cooldown.moc"

