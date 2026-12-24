#include "musicbox.h"

#include <QAudioFormat>
#include <QAudioSink>
#include <QCoreApplication>
#include <QMediaDevices>
#include <QtMath>

#include <cstring>

namespace {

struct Note { int midi; double beats; };   // midi 0 = silencio
struct Melody { const char *name; double beat; QVector<Note> notes; };

// Melodías tradicionales (dominio público)
const QVector<Melody> &melodies()
{
    static const QVector<Melody> list = {
        // Noche de paz (Franz Gruber, 1818) — en 6/8, la unidad es la corchea
        { QT_TRANSLATE_NOOP("MusicBox", "Noche de paz"), 0.24, {
              {67, 3}, {69, 1}, {67, 2}, {64, 6}, {67, 3}, {69, 1}, {67, 2}, {64, 6},
              {74, 4}, {74, 2}, {71, 6}, {72, 4}, {72, 2}, {67, 6},
              {69, 4}, {69, 2}, {72, 3}, {71, 1}, {69, 2}, {67, 3}, {69, 1}, {67, 2}, {64, 6},
              {69, 4}, {69, 2}, {72, 3}, {71, 1}, {69, 2}, {67, 3}, {69, 1}, {67, 2}, {64, 6},
              {74, 4}, {74, 2}, {77, 3}, {74, 1}, {71, 2}, {72, 6}, {76, 6},
              {72, 3}, {67, 1}, {64, 2}, {67, 3}, {65, 1}, {62, 2}, {60, 12} } },
        // Jingle Bells (James Lord Pierpont, 1857) — el estribillo
        { QT_TRANSLATE_NOOP("MusicBox", "Jingle Bells"), 0.27, {
              {64, 1}, {64, 1}, {64, 2}, {64, 1}, {64, 1}, {64, 2},
              {64, 1}, {67, 1}, {60, 1.5}, {62, 0.5}, {64, 4},
              {65, 1}, {65, 1}, {65, 1.5}, {65, 0.5}, {65, 1}, {64, 1}, {64, 1}, {64, 0.5}, {64, 0.5},
              {64, 1}, {62, 1}, {62, 1}, {64, 1}, {62, 2}, {67, 2},
              {64, 1}, {64, 1}, {64, 2}, {64, 1}, {64, 1}, {64, 2},
              {64, 1}, {67, 1}, {60, 1.5}, {62, 0.5}, {64, 4},
              {65, 1}, {65, 1}, {65, 1.5}, {65, 0.5}, {65, 1}, {64, 1}, {64, 1}, {64, 0.5}, {64, 0.5},
              {67, 1}, {67, 1}, {65, 1}, {62, 1}, {60, 4} } },
        // We Wish You a Merry Christmas (tradicional inglés) — en 3/4
        { QT_TRANSLATE_NOOP("MusicBox", "Les deseamos feliz Navidad"), 0.36, {
              {67, 1},
              {72, 1}, {72, 0.5}, {74, 0.5}, {72, 0.5}, {71, 0.5}, {69, 1}, {69, 1}, {69, 1},
              {74, 1}, {74, 0.5}, {76, 0.5}, {74, 0.5}, {72, 0.5}, {71, 1}, {67, 1}, {67, 1},
              {76, 1}, {76, 0.5}, {77, 0.5}, {76, 0.5}, {74, 0.5}, {72, 1}, {69, 1}, {67, 0.5}, {67, 0.5},
              {69, 1}, {74, 1}, {71, 1}, {72, 3} } },
    };
    return list;
}

constexpr double kGap = 2.0;   // segundos de silencio entre una canción y la siguiente

} // namespace

// Sintetizador: lee las notas y suma las "púas" que siguen sonando.
class Generator : public QIODevice
{
public:
    explicit Generator(int sampleRate, QObject *parent = nullptr)
        : QIODevice(parent), m_rate(sampleRate) {}

    void setMelody(int melody)
    {
        m_choice = melody;
        m_current = melody > 0 ? melody - 1 : 0;
        m_index = 0;
        m_wait = 0;
    }

    // Genera n muestras (mono, -1..1)
    void synth(float *out, qint64 n)
    {
        const QVector<Melody> &list = melodies();
        for (qint64 i = 0; i < n; ++i) {
            while (m_wait <= 0) {
                const Melody &m = list[m_current];
                if (m_index >= m.notes.size()) {
                    // Fin de la canción: pausa y la siguiente (o la misma)
                    m_index = 0;
                    if (m_choice == 0)
                        m_current = (m_current + 1) % list.size();
                    m_wait += qint64(kGap * m_rate);
                    continue;
                }
                const Note &note = m.notes[m_index++];
                if (note.midi > 0)
                    strike(note.midi, m_index == 1 || note.beats >= 3 ? 1.0 : 0.8);
                m_wait += qMax<qint64>(1, qint64(note.beats * m.beat * m_rate));
            }
            --m_wait;

            double v = 0;
            for (Voice &vo : m_voices) {
                const double t = double(vo.age) / m_rate;
                const double attack = qMin(1.0, t / 0.004);
                const double env = attack * vo.amp * std::exp(-t * vo.decay);
                // Púa de metal: fundamental, octava y un parcial inarmónico que se apaga rápido
                v += env * (vo.im[0] + 0.25 * vo.im[1] + 0.12 * std::exp(-t * 9.0) * vo.im[2]);
                for (int k = 0; k < 3; ++k) {   // osciladores que giran: sin llamar a sin()
                    const double re = vo.re[k] * vo.cr[k] - vo.im[k] * vo.ci[k];
                    vo.im[k] = vo.re[k] * vo.ci[k] + vo.im[k] * vo.cr[k];
                    vo.re[k] = re;
                }
                ++vo.age;
            }
            m_voices.erase(std::remove_if(m_voices.begin(), m_voices.end(),
                                          [this](const Voice &vo) { return vo.age > m_rate * 3; }),
                           m_voices.end());
            out[i] = float(std::tanh(v * 0.32));   // suave limitador
        }
    }

protected:
    qint64 readData(char *data, qint64 maxlen) override
    {
        const qint64 n = qMin<qint64>(maxlen / 2, m_rate / 10);   // como mucho 100 ms cada vez
        QVector<float> buf(n);
        synth(buf.data(), n);
        auto *out = reinterpret_cast<qint16 *>(data);
        for (qint64 i = 0; i < n; ++i)
            out[i] = qint16(qBound(-1.0f, buf[i], 1.0f) * 32000);
        return n * 2;
    }
    qint64 writeData(const char *, qint64) override { return -1; }
    qint64 bytesAvailable() const override { return m_rate * 2 / 10 + QIODevice::bytesAvailable(); }
    bool isSequential() const override { return true; }

private:
    void strike(int midi, double amp)
    {
        Voice v;
        const double f = 440.0 * std::pow(2.0, (midi + 12 - 69) / 12.0);   // una octava arriba: suena a caja de música
        static const double partials[3] = { 1.0, 2.0, 5.4 };
        for (int k = 0; k < 3; ++k) {
            const double step = 2 * M_PI * f * partials[k] / m_rate;
            v.re[k] = 1;
            v.im[k] = 0;
            v.cr[k] = std::cos(step);
            v.ci[k] = std::sin(step);
        }
        v.amp = amp;
        v.decay = 1.6 + (midi - 60) * 0.05;   // las notas agudas se apagan antes
        m_voices << v;
    }

    struct Voice { double re[3], im[3], cr[3], ci[3]; double amp = 1, decay = 2; qint64 age = 0; };
    int m_rate;
    int m_choice = 0;
    int m_current = 0;
    int m_index = 0;
    qint64 m_wait = 0;
    QVector<Voice> m_voices;
};

MusicBox::MusicBox(QObject *parent)
    : QObject(parent)
{
}

MusicBox::~MusicBox()
{
    setEnabled(false);
}

QStringList MusicBox::melodyNames()
{
    QStringList names { QCoreApplication::translate("MusicBox", "Todas, una tras otra") };
    for (const Melody &m : melodies())
        names << QCoreApplication::translate("MusicBox", m.name);
    return names;
}

void MusicBox::setEnabled(bool on)
{
    if (on == m_enabled)
        return;
    m_enabled = on;
    if (!on) {
        if (m_sink) {
            m_sink->stop();
            delete m_sink;
            m_sink = nullptr;
        }
        delete m_gen;
        m_gen = nullptr;
        return;
    }

    const QAudioDevice dev = QMediaDevices::defaultAudioOutput();
    if (dev.isNull()) {
        qWarning("Caja de música: no hay salida de audio");
        return;
    }
    QAudioFormat fmt;
    fmt.setSampleRate(44100);
    fmt.setChannelCount(1);
    fmt.setSampleFormat(QAudioFormat::Int16);
    if (!dev.isFormatSupported(fmt)) {
        fmt.setSampleRate(dev.preferredFormat().sampleRate());
        if (!dev.isFormatSupported(fmt)) {
            qWarning("Caja de música: formato de audio no admitido");
            return;
        }
    }
    m_gen = new Generator(fmt.sampleRate(), this);
    m_gen->setMelody(m_melody);
    m_gen->open(QIODevice::ReadOnly);
    m_sink = new QAudioSink(dev, fmt, this);
    m_sink->setBufferSize(fmt.bytesForDuration(250000));
    setVolume(m_volume);
    m_sink->start(m_gen);
}

void MusicBox::setVolume(int volume)
{
    m_volume = qBound(0, volume, 100);
    if (m_sink)
        m_sink->setVolume(float(QAudio::convertVolume(m_volume / 100.0, QAudio::LogarithmicVolumeScale,
                                                      QAudio::LinearVolumeScale)));
}

void MusicBox::setMelody(int melody)
{
    melody = qBound(0, melody, int(melodies().size()));
    if (melody == m_melody)
        return;
    m_melody = melody;
    if (m_gen)
        m_gen->setMelody(melody);
}

QByteArray MusicBox::render(int melody, double seconds, int sampleRate)
{
    Generator g(sampleRate);
    g.setMelody(melody);
    const qint64 n = qint64(seconds * sampleRate);
    QVector<float> buf(n);
    g.synth(buf.data(), n);
    QByteArray out(n * 2, Qt::Uninitialized);
    auto *p = reinterpret_cast<qint16 *>(out.data());
    for (qint64 i = 0; i < n; ++i)
        p[i] = qint16(qBound(-1.0f, buf[i], 1.0f) * 32000);
    return out;
}
