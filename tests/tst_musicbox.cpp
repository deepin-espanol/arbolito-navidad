#include "musicbox.h"

#include <QElapsedTimer>
#include <QTest>

#include <cmath>

// La caja de música se prueba sin tarjeta de sonido: se genera el audio en memoria.
class TestMusicBox : public QObject
{
    Q_OBJECT
private slots:
    void names()
    {
        const QStringList names = MusicBox::melodyNames();
        QCOMPARE(names.size(), 4);   // "Todas" + 3 villancicos
        for (const QString &n : names)
            QVERIFY(!n.isEmpty());
    }

    void everyMelodySounds_data()
    {
        QTest::addColumn<int>("melody");
        for (int i = 1; i < MusicBox::melodyNames().size(); ++i)
            QTest::newRow(qPrintable(MusicBox::melodyNames()[i])) << i;
    }
    void everyMelodySounds()
    {
        QFETCH(int, melody);
        const int rate = 22050;
        const QByteArray pcm = MusicBox::render(melody, 6.0, rate);
        QCOMPARE(pcm.size(), 6 * rate * 2);
        const auto *s = reinterpret_cast<const qint16 *>(pcm.constData());
        const int n = pcm.size() / 2;
        int peak = 0;
        double energy = 0;
        for (int i = 0; i < n; ++i) {
            peak = qMax(peak, std::abs(int(s[i])));
            energy += double(s[i]) * s[i];
        }
        const double rms = std::sqrt(energy / n);
        QVERIFY2(rms > 1500, qPrintable(QString::number(rms)));   // se oye
        QVERIFY(peak < 32000);                                      // y no satura
        // Empieza con una nota (no con silencio)
        int firstPeak = 0;
        for (int i = 0; i < rate / 10; ++i)
            firstPeak = qMax(firstPeak, std::abs(int(s[i])));
        QVERIFY(firstPeak > 3000);
    }

    // Todas seguidas: la canción termina, hay una pausa y empieza la siguiente
    void playsAllInTurn()
    {
        const int rate = 8000;
        const QByteArray pcm = MusicBox::render(0, 80.0, rate);
        const auto *s = reinterpret_cast<const qint16 *>(pcm.constData());
        const int window = rate / 4;
        int quiet = 0;
        for (int w = 0; w + window <= pcm.size() / 2; w += window) {
            int peak = 0;
            for (int i = w; i < w + window; ++i)
                peak = qMax(peak, std::abs(int(s[i])));
            if (peak < 400)
                ++quiet;
        }
        QVERIFY(quiet >= 2);   // al menos una pausa entre canciones
    }

    // Generar el audio tiene que ir más rápido que el tiempo real (suena mientras
    // usas el equipo). En un equipo normal 20 s salen en ~0,3 s; el límite es
    // amplio porque el CI compila arm64, riscv64 y loong64 emulados con QEMU,
    // donde todo va 10-25 veces más lento.
    void isCheap()
    {
        QElapsedTimer t;
        t.start();
        MusicBox::render(2, 20.0, 44100);
        QVERIFY2(t.elapsed() < 20000, qPrintable(QString::number(t.elapsed()) + " ms"));
        qInfo("20 s de audio en %lld ms", t.elapsed());
    }
};

QTEST_GUILESS_MAIN(TestMusicBox)
#include "tst_musicbox.moc"
