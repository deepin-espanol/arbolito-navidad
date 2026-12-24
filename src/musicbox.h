#pragma once

#include <QIODevice>
#include <QObject>
#include <QPointer>
#include <QStringList>
#include <QVector>

class QAudioSink;

// Caja de música: villancicos de dominio público sintetizados al momento
// (no hay archivos de audio). El sonido imita las púas de metal de una caja
// de música: ataque rápido y una cola que se apaga poco a poco.
class MusicBox : public QObject
{
    Q_OBJECT
public:
    explicit MusicBox(QObject *parent = nullptr);
    ~MusicBox() override;

    static QStringList melodyNames();   // la primera es "Todas"

    void setEnabled(bool on);
    void setVolume(int volume);          // 0..100
    void setMelody(int melody);          // 0 = todas seguidas

    // Para las pruebas: genera `seconds` segundos de audio (mono, 16 bits)
    static QByteArray render(int melody, double seconds, int sampleRate = 22050);

private:
    QAudioSink *m_sink = nullptr;
    class Generator *m_gen = nullptr;
    bool m_enabled = false;
    int m_volume = 40;
    int m_melody = 0;
};
