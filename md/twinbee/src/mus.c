#include "mus.h"
#include "stage.h"
#include "music.h"
#include "sfx.h"
#include "ra.h"

// Images de lancement des thèmes des stages et de leurs boss.
static const s16 mStart[6] = { 0, 60, 53, 62, 59, 66 };
static const s16 mBoss[6] = { 14620, 11815, 15084, 9889, 9211, 8933 };
static const u8 mBossTrack[6] = { MUS_BOSS_A, MUS_BOSS_A, MUS_BOSS_B, MUS_BOSS_B, MUS_BOSS_A, MUS_BOSS_6 };

// Chaque piste a sa propre banque PCM, pour éviter la limite du pack multi-pistes.
static const u8* const tracks[MUS_COUNT] =
{
    [MUS_TITLE] = music_title,
    [MUS_STAGE1] = music_stage1, [MUS_STAGE2] = music_stage2, [MUS_STAGE3] = music_stage3,
    [MUS_STAGE4] = music_stage4, [MUS_STAGE5] = music_stage5, [MUS_STAGE6] = music_stage6,
    [MUS_BOSS_A] = music_boss_a, [MUS_BOSS_B] = music_boss_b, [MUS_BOSS_6] = music_boss_6,
    [MUS_CLEAR] = music_clear, [MUS_GAMEOVER] = music_gameover, [MUS_KONAMI] = music_konami,
    [MUS_STORY] = music_story, [MUS_ENDING] = music_ending,
};

void MUS_init(void) { XGM2_loadDriver(TRUE); }

// Le DAC partage le canal FM 6. Le couper à la sortie évite une queue PCM
// audible pendant que le Z80 termine ses tampons.
static void setDacEnabled(bool enabled)
{
    static bool dacEnabled;
    if (enabled == dacEnabled) return;
    dacEnabled = enabled;
    Z80_requestBus(TRUE);
    YM2612_writeReg(1, 0xB6, enabled ? 0xC0 : 0);
    YM2612_writeReg(0, 0x2B, enabled ? 0x80 : 0);
    Z80_releaseBus();
}

static void playTrack(u16 track, s8 loops)
{
    XGM2_stopPCM(SOUND_PCM_CH1);
    setDacEnabled(TRUE);
    XGM2_setLoopNumber(loops);
    XGM2_play(tracks[track]);
}

static void switchTrack(u16 track, s8 loops)
{
    MUS_stop();
    SYS_doVBlankProcess();
    SYS_doVBlankProcess();
    playTrack(track, loops);
}

void MUS_play(u16 track) { switchTrack(track, -1); }
void MUS_playOnce(u16 track) { switchTrack(track, 0); }
void MUS_playNow(u16 track) { playTrack(track, 0); }
void MUS_stop(void)
{
    XGM2_stop();
    XGM2_stopPCM(SOUND_PCM_CH1);
    XGM2_stopPCM(SOUND_PCM_CH2);
    XGM2_stopPCM(SOUND_PCM_CH3);
    setDacEnabled(FALSE);
}

void MUS_stageUpdate(s16 frame)
{
    const u16 stage = stageNo - 1;
    if (frame == mStart[stage]) playTrack(MUS_STAGE1 + stage, -1);
    else if (frame == mBoss[stage]) playTrack(mBossTrack[stage], -1);
}

void MUS_storyCue(void) { MUS_playNow(MUS_STORY); }
void MUS_storyCueStop(void) { MUS_stop(); }
void MUS_endingCue(void) { playTrack(MUS_ENDING, -1); }

u16 MUS_customsCue(void)
{
    const u16 rate = 13300;
    const u16 refresh = IS_PAL_SYSTEM ? 50 : 60;
    setDacEnabled(TRUE);
    XGM2_playPCMEx(customs_voice, sizeof(customs_voice), SOUND_PCM_CH2, 4, FALSE, FALSE);
    return (sizeof(customs_voice) * refresh + rate - 1) / rate;
}

// Le pack ne contient pas le morceau propre à la saynète.
void MUS_saynCue(void) {}
void MUS_saynCueStop(void) {}

typedef struct
{
    const u8* sample;
    u16 length;
    u16 packedLength;
    bool halfRate;
} Effect;

#define OPTION_PCM_CAPACITY 19968
static void* optionPcmBuffer;

// Ressources PCM préparées à partir des VGM du pack.
static const Effect effects[0x41] =
{
#define SFX_SAMPLE(code, half) [0x##code] = { sfx_pack_##code, sizeof(sfx_pack_##code), 0, half }
#define SFX_PACKED(code, size, packed) [0x##code] = { sfx_z_##code, size, packed, TRUE }
#include "sfx_pack.h"
#undef SFX_PACKED
#undef SFX_SAMPLE
};

static void stopOptionPcm(void)
{
    XGM2_stopPCM(SOUND_PCM_CH3);
    SYS_doVBlankProcess();
    while (XGM2_isPlayingPCM(SOUND_PCM_CH3_MSK)) SYS_doVBlankProcess();
}

void SFX_releaseOptionBuffer(void)
{
    if (!optionPcmBuffer) return;
    stopOptionPcm();
    MEM_free(optionPcmBuffer);
    optionPcmBuffer = NULL;
}

static void playEffect(u16 id, SoundPCMChannel channel, u8 priority)
{
    if (id >= sizeof(effects) / sizeof(effects[0])) return;
    const Effect* effect = &effects[id];
    const u8* sample = effect->sample;
    if (!sample) return;
    if (effect->packedLength)
    {
        // Seuls des effets du test sonore passent par ce tampon temporaire.
        if (effect->length > OPTION_PCM_CAPACITY) return;
        if (optionPcmBuffer) stopOptionPcm();
        else optionPcmBuffer = MEM_alloc(OPTION_PCM_CAPACITY + 255);
        if (!optionPcmBuffer) return;
        u8* const decoded = (u8*) (((u32) optionPcmBuffer + 255) & ~255UL);
        RA_unz(sample, sample + effect->packedLength, decoded);
        sample = decoded;
    }
    setDacEnabled(TRUE);
    XGM2_playPCMEx(sample, effect->length, channel, priority, effect->halfRate, FALSE);
}

typedef struct
{
    u8 packId, channel, priority;
} GameEffect;

void SFX_play(u16 id)
{
    static const GameEffect gameEffects[] =
    {
        [SFX_SHOT]    = { 0x17, SOUND_PCM_CH2, 1 },
        [SFX_BOOM]    = { 0x1B, SOUND_PCM_CH3, 2 },
        [SFX_BELLHIT] = { 0x1A, SOUND_PCM_CH3, 2 },
        [SFX_BELLGET] = { 0x19, SOUND_PCM_CH3, 3 },
        [SFX_POWER]   = { 0x28, SOUND_PCM_CH3, 3 },
        [SFX_DEATH1]  = { 0x2F, SOUND_PCM_CH2, 3 },
        [SFX_FALL]    = { 0x05, SOUND_PCM_CH3, 3 },
        [SFX_RESP1]   = { 0x31, SOUND_PCM_CH2, 3 },
        [SFX_RESP2]   = { 0x08, SOUND_PCM_CH3, 3 },
        [SFX_BOMB]    = { 0x18, SOUND_PCM_CH2, 2 },
        [SFX_BIG]     = { 0x1D, SOUND_PCM_CH3, 3 },
        [SFX_BHIT]    = { 0x1F, SOUND_PCM_CH3, 2 },
        [SFX_BHIT2]   = { 0x35, SOUND_PCM_CH3, 2 },
        [SFX_BDEAD]   = { 0x34, SOUND_PCM_CH3, 3 },
        [SFX_BXPL]    = { 0x40, SOUND_PCM_CH3, 3 },
    };
    if (id >= sizeof(gameEffects) / sizeof(gameEffects[0])) return;
    const GameEffect* effect = &gameEffects[id];
    playEffect(effect->packId, effect->channel, effect->priority);
}

void SFX_playPce(u16 id)
{
    if (id == 0x0B) MUS_playOnce(MUS_KONAMI);
    else playEffect(id, SOUND_PCM_CH3, 2);
}
