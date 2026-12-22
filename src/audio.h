// PDungeon sound: sound effects + looping music mixed into one 22.05 kHz mono stream.
// Qt Mobility QAudioOutput (the same thing NPlayer uses) pulls the mixed samples.
// Without PD_SOUND (desktop tests) the mixer still works but nothing is played.
#ifndef AUDIO_H
#define AUDIO_H

#include <QtCore/QIODevice>
#include <QtCore/QByteArray>
#include <QtCore/QString>

enum SoundId {
    SND_HIT, SND_MISS, SND_DESCEND, SND_LEVELUP, SND_DEATH, SND_ITEM, SND_GOLD, SND_DRINK,
    SND_READ, SND_EAT, SND_DEW, SND_ZAP, SND_ALERT, SND_UNLOCK, SND_BOSS, SND_FALL, SND_TRAP,
    SND_SECRET, SND_TELEPORT, SND_EVOKE, SND_BURN, SND_LIGHTNING, SND_BLAST, SND_SHATTER,
    SND_PLANT, SND_CURSED, SND_MASTERY, SND_DOOR, SND_CLICK, SND_COUNT
};

class Audio : public QIODevice
{
public:
    Audio();
    ~Audio();
    void start();                         // open the output (call once, after the window exists)
    void play(int id, int vol = 100);     // vol 0..100
    void setEnabled(bool on);
    bool enabled() const { return m_on; }
    // master volume level: 0 = off, 1 = low, 2 = medium, 3 = loud
    int  level() const { return m_on ? m_level : 0; }
    void setLevel(int l);
    void setMusic(bool on) { m_music = on; }
    // QIODevice
    bool isSequential() const { return true; }
    qint64 bytesAvailable() const { return 8192 + QIODevice::bytesAvailable(); }
protected:
    qint64 readData(char* data, qint64 maxlen);
    qint64 writeData(const char*, qint64) { return 0; }
private:
    struct Voice { const qint16* data; int count; int pos; int vol; };
    enum { VOICES = 8 };
    QByteArray m_pcm[SND_COUNT];
    QByteArray m_musicPcm;
    Voice m_v[VOICES];
    int m_musicPos;
    bool m_on, m_music, m_started;
    int m_level;
    quint32 m_lastPlay[SND_COUNT];
    void* m_out;                          // QAudioOutput*
};

extern Audio* g_audio;
inline void playSound(int id, int vol = 100) { if (g_audio) g_audio->play(id, vol); }

#endif
