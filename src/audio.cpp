#include "audio.h"
#include <QtCore/QFile>
#include <QtCore/QTime>
#include <string.h>
#ifdef PD_SOUND
#include <QAudioOutput>
#include <QAudioFormat>
#endif

Audio* g_audio = 0;

static const char* NAMES[SND_COUNT] = {
    "hit", "miss", "descend", "levelup", "death", "item", "gold", "drink",
    "read", "eat", "dewdrop", "zap", "alert", "unlock", "boss", "falling", "trap",
    "secret", "teleport", "evoke", "burning", "lightning", "blast", "shatter",
    "plant", "cursed", "mastery", "door_open", "click"
};

static quint32 nowMs()
{
    QTime t = QTime::currentTime();
    return (quint32)(t.hour() * 3600000 + t.minute() * 60000 + t.second() * 1000 + t.msec());
}

Audio::Audio()
    : m_musicPos(0), m_on(true), m_music(true), m_started(false), m_level(2), m_out(0)
{
    memset(m_v, 0, sizeof(m_v));
    memset(m_lastPlay, 0, sizeof(m_lastPlay));
    for (int i = 0; i < SND_COUNT; i++) {
        QFile f(QString(":/assets/snd/%1.pcm").arg(NAMES[i]));
        if (f.open(QIODevice::ReadOnly))
            m_pcm[i] = f.readAll();
    }
    QFile mf(":/assets/snd/music.pcm");
    if (mf.open(QIODevice::ReadOnly))
        m_musicPcm = mf.readAll();
    open(QIODevice::ReadOnly);
}

Audio::~Audio()
{
#ifdef PD_SOUND
    if (m_out) {
        QAudioOutput* o = (QAudioOutput*)m_out;
        o->stop();
        delete o;
    }
#endif
}

void Audio::start()
{
#ifdef PD_SOUND
    if (m_started)
        return;
    m_started = true;
    QAudioFormat fmt;
    fmt.setFrequency(22050);
    fmt.setChannels(1);
    fmt.setSampleSize(16);
    fmt.setCodec("audio/pcm");
    fmt.setByteOrder(QAudioFormat::LittleEndian);
    fmt.setSampleType(QAudioFormat::SignedInt);
    QAudioOutput* o = new QAudioOutput(fmt);
    o->setBufferSize(16384);
    m_out = o;
    o->start(this);
#endif
}

void Audio::setEnabled(bool on)
{
    m_on = on;
    if (!on)
        memset(m_v, 0, sizeof(m_v));
}

void Audio::setLevel(int l)
{
    if (l < 0) l = 0;
    if (l > 3) l = 3;
    if (l == 0) {
        setEnabled(false);
        return;
    }
    m_level = l;
    m_on = true;
}

void Audio::play(int id, int vol)
{
    if (!m_on || id < 0 || id >= SND_COUNT || m_pcm[id].isEmpty())
        return;
    quint32 t = nowMs();
    if (t - m_lastPlay[id] < 60)               // never stack the same sound on top of itself
        return;
    m_lastPlay[id] = t;
    int slot = -1;
    for (int i = 0; i < VOICES; i++)
        if (!m_v[i].data) { slot = i; break; }
    if (slot < 0) {                             // steal the voice that is furthest along
        int best = 0;
        for (int i = 1; i < VOICES; i++)
            if (m_v[i].pos > m_v[best].pos) best = i;
        slot = best;
    }
    m_v[slot].data = (const qint16*)m_pcm[id].constData();
    m_v[slot].count = m_pcm[id].size() / 2;
    m_v[slot].pos = 0;
    m_v[slot].vol = vol < 0 ? 0 : vol > 100 ? 100 : vol;
}

// mixes 22.05 kHz mono; the music is 11.025 kHz so each of its samples is used twice
static const int MASTER[4] = { 0, 12, 30, 70 };

qint64 Audio::readData(char* data, qint64 maxlen)
{
    int n = (int)(maxlen / 2);
    qint16* out = (qint16*)data;
    const qint16* mus = (const qint16*)m_musicPcm.constData();
    int mcount = m_musicPcm.size() / 2;
    bool mixMusic = m_on && m_music && mcount > 0;
    for (int i = 0; i < n; i++) {
        int s = 0;
        if (mixMusic) {
            s += (mus[m_musicPos >> 1] * 22) / 100;       // music sits under the effects
            if (++m_musicPos >= mcount * 2) m_musicPos = 0;
        }
        for (int v = 0; v < VOICES; v++) {
            Voice& vo = m_v[v];
            if (!vo.data) continue;
            s += (vo.data[vo.pos] * vo.vol) / 100;
            if (++vo.pos >= vo.count) vo.data = 0;
        }
        s = (s * MASTER[m_level]) / 100;
        if (s > 32767) s = 32767;
        else if (s < -32768) s = -32768;
        out[i] = (qint16)s;
    }
    return (qint64)n * 2;
}
