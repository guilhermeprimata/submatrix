/* SUBMATRIX - parameter map, 64 heavy-bass presets, micro-variation engine and 16 factory Matrix patterns */
#include "smx/presets.h"
#include "smx/dsp.h"
#include <string.h>

const smx_param_desc_t smx_param_desc[P_COUNT] = {
    [P_O1W] = {"O1WAVE", 0, 31}, [P_O2W] = {"O2WAVE", 0, 31}, [P_O2SEMI] = {"O2SEMI", -24, 24}, [P_O2FINE] = {"O2FINE", -50, 50},
    [P_OMIX] = {"OSCMIX", 0, 127}, [P_PHMODE] = {"PHMODE", 0, 2}, [P_PHAMT] = {"PHASE", 0, 127},
    [P_SUBW] = {"SUBWAV", 0, 2}, [P_SUBOCT] = {"SUBOCT", 0, 1}, [P_SUBLVL] = {"SUBLVL", 0, 127},
    [P_FM] = {"FM", 0, 127}, [P_RING] = {"RING", 0, 127}, [P_NOISE] = {"NOISE", 0, 127},
    [P_F1TYPE] = {"F1TYPE", 0, 4}, [P_CUT] = {"CUTOFF", 0, 127}, [P_RESO] = {"RESO", 0, 127}, [P_KBD] = {"KBDTRK", 0, 127},
    [P_FENV] = {"FENVAM", -64, 63}, [P_FDRV] = {"FDRIVE", 0, 127},
    [P_F2TYPE] = {"F2TYPE", 0, 4}, [P_F2CUT] = {"F2CUT", 0, 127},
    [P_AA] = {"AMP.A", 0, 127}, [P_AD] = {"AMP.D", 0, 127}, [P_AS] = {"AMP.S", 0, 127}, [P_AR] = {"AMP.R", 0, 127},
    [P_FA] = {"FLT.A", 0, 127}, [P_FD] = {"FLT.D", 0, 127}, [P_FS] = {"FLT.S", 0, 127}, [P_FR] = {"FLT.R", 0, 127},
    [P_MA] = {"MOD.A", 0, 127}, [P_MD] = {"MOD.D", 0, 127}, [P_MS] = {"MOD.S", 0, 127}, [P_MR] = {"MOD.R", 0, 127},
    [P_MDEST] = {"MODDST", 0, 6}, [P_MAMT] = {"MODAMT", -64, 63},
    [P_L1W] = {"L1WAVE", 0, 7}, [P_L1RATE] = {"L1RATE", 0, 127}, [P_L1SYNC] = {"L1SYNC", 0, 11}, [P_L1AMT] = {"L1AMT", -64, 63}, [P_L1DEST] = {"L1DEST", 0, 10},
    [P_L2W] = {"L2WAVE", 0, 7}, [P_L2RATE] = {"L2RATE", 0, 127}, [P_L2SYNC] = {"L2SYNC", 0, 11}, [P_L2AMT] = {"L2AMT", -64, 63}, [P_L2DEST] = {"L2DEST", 0, 10},
    [P_GLIDE] = {"GLIDE", 0, 127}, [P_GMODE] = {"GLMODE", 0, 2},
    [P_WARM] = {"WARM", 0, 127}, [P_BRIGHT] = {"BRIGHT", 0, 127}, [P_CONTOUR] = {"CONTUR", 0, 127}, [P_DRIVE] = {"DRIVE", 0, 127},
    [P_LEVEL] = {"LEVEL", 0, 127}, [P_VEL] = {"VELSEN", 0, 127}, [P_RETRIG] = {"RETRIG", 0, 2}
};

typedef struct { uint8_t p; int8_t v; } kv_t;
#define O(p, v) { (uint8_t)(p), (int8_t)(v) }
#define END { (uint8_t)P_COUNT, 0 }

static const int8_t k_base[P_COUNT] = {
    [P_O1W] = 0, [P_O2W] = 0, [P_PHAMT] = 40, [P_CUT] = 70, [P_RESO] = 20, [P_KBD] = 40, [P_FENV] = 30, [P_FDRV] = 10,
    [P_F2CUT] = 90, [P_AD] = 60, [P_AS] = 90, [P_AR] = 30, [P_FD] = 55, [P_FS] = 20, [P_FR] = 30,
    [P_MD] = 40, [P_MR] = 30, [P_L1RATE] = 40, [P_L2RATE] = 40, [P_GLIDE] = 20, [P_GMODE] = 1,
    [P_WARM] = 40, [P_BRIGHT] = 20, [P_CONTOUR] = 30, [P_DRIVE] = 15, [P_LEVEL] = 64, [P_VEL] = 60
};

/* 16 archetypes: sparse overrides on top of k_base */
static const kv_t k_arch[16][30] = {
/*0  PHASE SAW  */ { O(P_O1W,0), O(P_PHMODE,PH_SUB), O(P_PHAMT,48), O(P_SUBLVL,80), O(P_CUT,64), O(P_RESO,36), O(P_FENV,34), O(P_FD,48), O(P_FS,20), O(P_AD,70), O(P_AS,105), O(P_WARM,50), O(P_CONTOUR,40), O(P_BRIGHT,28), END },
/*1  PHASE MUL  */ { O(P_O1W,0), O(P_O2W,1), O(P_OMIX,40), O(P_O2FINE,-10), O(P_PHMODE,PH_MUL), O(P_PHAMT,60), O(P_SUBLVL,85), O(P_CUT,58), O(P_RESO,42), O(P_FENV,40), O(P_F2TYPE,F2_LP), O(P_F2CUT,78), O(P_AS,105), O(P_WARM,55), O(P_CONTOUR,45), O(P_L1W,LW_SINE), O(P_L1RATE,40), O(P_L1AMT,18), O(P_L1DEST,LD_PHASE), END },
/*2  MOOG 3SAW  */ { O(P_O1W,0), O(P_O2W,0), O(P_O2FINE,7), O(P_OMIX,64), O(P_SUBW,2), O(P_SUBLVL,75), O(P_CUT,56), O(P_RESO,30), O(P_FENV,38), O(P_FD,58), O(P_FS,15), O(P_KBD,50), O(P_AD,80), O(P_AS,110), O(P_WARM,55), O(P_CONTOUR,50), O(P_DRIVE,30), END },
/*3  SH101      */ { O(P_O1W,4), O(P_O2W,0), O(P_SUBW,2), O(P_SUBLVL,100), O(P_CUT,52), O(P_RESO,30), O(P_FENV,30), O(P_FD,40), O(P_AD,50), O(P_AS,70), O(P_AR,22), O(P_WARM,50), END },
/*4  ACID 303   */ { O(P_O1W,7), O(P_CUT,42), O(P_RESO,90), O(P_FENV,48), O(P_FD,45), O(P_FS,0), O(P_AD,45), O(P_AS,90), O(P_AR,20), O(P_FDRV,40), O(P_DRIVE,40), O(P_GLIDE,40), O(P_GMODE,GL_LEGATO), O(P_KBD,20), O(P_WARM,45), O(P_SUBLVL,25), END },
/*5  FM SOLID   */ { O(P_O1W,16), O(P_O2W,3), O(P_FM,55), O(P_SUBLVL,60), O(P_CUT,100), O(P_RESO,0), O(P_MDEST,MD_FM), O(P_MAMT,40), O(P_MD,38), O(P_MS,0), O(P_AD,55), O(P_AS,80), O(P_WARM,40), O(P_BRIGHT,40), END },
/*6  LATELY     */ { O(P_O1W,17), O(P_O2W,3), O(P_FM,45), O(P_SUBLVL,55), O(P_CUT,96), O(P_MDEST,MD_FM), O(P_MAMT,30), O(P_MD,44), O(P_AD,64), O(P_AS,70), O(P_WARM,45), O(P_BRIGHT,38), END },
/*7  REESE      */ { O(P_O1W,0), O(P_O2W,0), O(P_O2FINE,18), O(P_OMIX,64), O(P_SUBLVL,80), O(P_CUT,54), O(P_RESO,25), O(P_F2TYPE,F2_LP), O(P_F2CUT,80), O(P_L1W,LW_TRI), O(P_L1RATE,25), O(P_L1AMT,8), O(P_L1DEST,LD_OSC2), O(P_CONTOUR,50), O(P_WARM,55), O(P_DRIVE,30), O(P_AA,8), O(P_AS,127), O(P_AR,40), END },
/*8  NEURO      */ { O(P_O1W,21), O(P_O2W,0), O(P_OMIX,30), O(P_FM,40), O(P_PHMODE,PH_MUL), O(P_PHAMT,50), O(P_SUBLVL,70), O(P_CUT,66), O(P_RESO,55), O(P_F2TYPE,F2_NOTCH), O(P_F2CUT,70), O(P_L1W,LW_SINE), O(P_L1SYNC,6), O(P_L1AMT,50), O(P_L1DEST,LD_CUT2), O(P_AS,127), O(P_WARM,60), O(P_DRIVE,35), END },
/*9  808 SUB    */ { O(P_O1W,27), O(P_SUBLVL,0), O(P_CUT,100), O(P_RESO,0), O(P_MDEST,MD_PITCH), O(P_MAMT,30), O(P_MD,30), O(P_MS,0), O(P_AD,85), O(P_AS,0), O(P_AR,40), O(P_WARM,70), O(P_DRIVE,40), O(P_BRIGHT,10), O(P_GLIDE,50), O(P_GMODE,GL_ALWAYS), O(P_FENV,0), END },
/*10 DUB SUB    */ { O(P_O1W,3), O(P_O2W,2), O(P_OMIX,30), O(P_SUBLVL,70), O(P_CUT,62), O(P_RESO,12), O(P_FENV,16), O(P_AD,90), O(P_AS,100), O(P_AR,50), O(P_WARM,55), O(P_CONTOUR,35), O(P_BRIGHT,4), END },
/*11 FUNK SLAP  */ { O(P_O1W,1), O(P_O2W,0), O(P_OMIX,50), O(P_O2SEMI,12), O(P_F1TYPE,F1_LP12), O(P_CUT,40), O(P_RESO,55), O(P_FENV,54), O(P_FD,32), O(P_FS,0), O(P_AD,40), O(P_AS,60), O(P_AR,18), O(P_SUBLVL,50), O(P_KBD,60), O(P_CONTOUR,60), O(P_BRIGHT,40), END },
/*12 DONK/ORGAN */ { O(P_O1W,9), O(P_O2W,3), O(P_FM,35), O(P_MDEST,MD_FM), O(P_MAMT,30), O(P_MD,34), O(P_SUBLVL,72), O(P_CUT,82), O(P_RESO,10), O(P_AD,56), O(P_AS,42), O(P_AR,24), O(P_WARM,55), O(P_BRIGHT,34), O(P_LEVEL,72), END },
/*13 TECHNO     */ { O(P_O1W,0), O(P_O2W,1), O(P_OMIX,35), O(P_O2FINE,6), O(P_SUBLVL,70), O(P_CUT,46), O(P_RESO,45), O(P_FENV,40), O(P_FD,36), O(P_FS,0), O(P_AD,36), O(P_AS,70), O(P_AR,20), O(P_WARM,50), O(P_CONTOUR,40), O(P_DRIVE,30), END },
/*14 INDUSTRIAL */ { O(P_O1W,31), O(P_O2W,0), O(P_OMIX,30), O(P_RING,30), O(P_NOISE,12), O(P_PHMODE,PH_SUB), O(P_PHAMT,40), O(P_SUBLVL,70), O(P_CUT,70), O(P_RESO,35), O(P_DRIVE,60), O(P_WARM,65), O(P_AS,100), END },
/*15 SYNTHWAVE  */ { O(P_O1W,6), O(P_O2W,1), O(P_OMIX,35), O(P_O2FINE,9), O(P_SUBLVL,60), O(P_CUT,66), O(P_RESO,25), O(P_FENV,28), O(P_FD,50), O(P_AD,52), O(P_AS,80), O(P_WARM,45), O(P_BRIGHT,34), END }
};

typedef struct { const char *name; uint8_t arch; kv_t o[10]; } preset_def_t;

static const preset_def_t k_presets[SMX_PRESETS] = {
/* BANK A - SUBTRACTOR CLASSICS */
{ "REASON SUB101", 0, { END } },
{ "PHASE SAW FAT", 0, { O(P_PHAMT,64), O(P_SUBLVL,95), O(P_WARM,60), END } },
{ "SUBTRACT HOLLOW", 0, { O(P_O1W,8), O(P_PHAMT,30), O(P_CUT,70), O(P_LEVEL,72), END } },
{ "DUAL FILTER PUNCH", 2, { O(P_F2TYPE,F2_LP), O(P_F2CUT,70), O(P_CONTOUR,70), O(P_FD,40), END } },
{ "MULTIPLY GROWL", 1, { END } },
{ "PLASTIC RUBBER", 11, { O(P_O1W,12), O(P_L1W,LW_SINE), O(P_L1RATE,60), O(P_L1AMT,10), O(P_L1DEST,LD_CUT1), END } },
{ "STEELY SUB", 0, { O(P_O1W,14), O(P_SUBLVL,95), O(P_CUT,74), END } },
{ "WARM ANALOG PULSE", 3, { O(P_O1W,11), O(P_WARM,70), END } },
/* BANK B - MOOG & ANALOG FAT */
{ "MINIMOOG 3-SAW", 2, { END } },
{ "TAURUS PEDAL", 2, { O(P_SUBLVL,100), O(P_CUT,40), O(P_AD,100), O(P_AS,110), O(P_AR,45), END } },
{ "SH-101 PUNCH", 3, { END } },
{ "PRO-ONE BITE", 2, { O(P_O2W,4), O(P_RESO,45), O(P_FENV,50), END } },
{ "JUNO SUB CHORUS", 15, { O(P_O1W,0), O(P_SUBLVL,85), O(P_CUT,60), O(P_PHMODE,PH_SUB), O(P_PHAMT,36), END } },
{ "MS-20 GRIT", 14, { O(P_F1TYPE,F1_LP12), O(P_RESO,60), O(P_NOISE,6), O(P_RING,12), END } },
{ "OB FAT BRASS BASS", 2, { O(P_FA,28), O(P_FENV,40), O(P_AD,100), O(P_WARM,60), END } },
{ "WARM LADDER DEEP", 10, { O(P_O1W,28), O(P_CUT,56), O(P_RESO,22), O(P_SUBLVL,85), END } },
/* BANK C - ACID & 303 SQUELCH */
{ "CLASSIC 303 SAW", 4, { END } },
{ "303 HOLLOW SQUARE", 4, { O(P_O1W,1), O(P_RESO,75), END } },
{ "LIQUID SQUELCH", 4, { O(P_RESO,100), O(P_CUT,36), O(P_GLIDE,70), END } },
{ "OVERDRIVE ACID", 4, { O(P_DRIVE,80), O(P_FDRV,90), END } },
{ "DARK PHRYGIAN 303", 4, { O(P_CUT,30), O(P_FENV,36), O(P_F2TYPE,F2_LP), O(P_F2CUT,60), O(P_WARM,60), END } },
{ "RUBBER RESONATOR", 4, { O(P_O1W,12), O(P_RESO,80), O(P_L1W,LW_SINE), O(P_L1RATE,70), O(P_L1AMT,10), O(P_L1DEST,LD_CUT1), END } },
{ "ACID TECHNO STAB", 4, { O(P_AD,52), O(P_AS,42), O(P_FD,36), O(P_RESO,70), O(P_SUBLVL,55), O(P_LEVEL,74), END } },
{ "DEEP ACID SUB", 4, { O(P_SUBLVL,90), O(P_CUT,28), O(P_O1W,29), O(P_RESO,70), END } },
/* BANK D - FM SOLID & LATELY */
{ "DX SOLID BASS", 5, { END } },
{ "TX LATELY BASS", 6, { END } },
{ "90S HOUSE ORGAN", 12, { END } },
{ "FM METALLIC SLAP", 5, { O(P_O1W,22), O(P_FM,80), O(P_MD,25), O(P_BRIGHT,50), END } },
{ "ELECTRO ZAP BASS", 5, { O(P_MDEST,MD_PITCH), O(P_MAMT,40), O(P_MD,20), O(P_AD,44), END } },
{ "GARAGE DONK", 12, { O(P_AD,54), O(P_AS,44), O(P_BRIGHT,40), O(P_LEVEL,74), END } },
{ "WOODY FM SUB", 5, { O(P_O1W,18), O(P_FM,30), O(P_SUBLVL,80), END } },
{ "CYBER FM GROWL", 5, { O(P_O1W,21), O(P_FM,70), O(P_PHMODE,PH_MUL), O(P_PHAMT,50), O(P_CUT,70), O(P_F1TYPE,F1_LP24), END } },
/* BANK E - REESE & NEURO WEIGHT */
{ "CLASSIC DETUNE REESE", 7, { END } },
{ "NOTCH SWEEPER", 7, { O(P_F2TYPE,F2_NOTCH), O(P_L2W,LW_SINE), O(P_L2SYNC,4), O(P_L2AMT,40), O(P_L2DEST,LD_CUT2), END } },
{ "NEURO RIPPER", 8, { END } },
{ "DARK DNB ROLLER", 7, { O(P_CUT,46), O(P_RESO,38), O(P_AD,60), O(P_AS,110), END } },
{ "PHASE MULTIPLY REESE", 1, { O(P_O2W,0), O(P_O2FINE,20), O(P_OMIX,64), END } },
{ "SUB-LOCKED MONSTER", 7, { O(P_SUBLVL,110), O(P_CUT,44), O(P_CONTOUR,65), END } },
{ "DIRTY TAPE REESE", 7, { O(P_O1W,28), O(P_WARM,80), O(P_DRIVE,50), END } },
{ "LIQUID WARM REESE", 7, { O(P_CUT,70), O(P_AA,12), O(P_WARM,40), O(P_BRIGHT,26), END } },
/* BANK F - 808 & SUB-WEIGHT */
{ "CLEAN PUNCH 808", 9, { END } },
{ "SATURATED TRUNK 808", 9, { O(P_DRIVE,75), O(P_WARM,85), END } },
{ "DRILL GLIDE SUB", 9, { O(P_GLIDE,80), O(P_GMODE,GL_ALWAYS), O(P_AD,100), END } },
{ "DUB SOUNDSYSTEM", 10, { END } },
{ "WARM SINE-TRI SUB", 10, { O(P_O1W,2), END } },
{ "BOOM BAP WARM LOW", 10, { O(P_O1W,27), O(P_AD,70), O(P_AS,40), END } },
{ "OVERDRIVEN TRAP 808", 9, { O(P_DRIVE,100), O(P_WARM,90), O(P_BRIGHT,20), END } },
{ "MISSING-FUND GIANT", 9, { O(P_O1W,26), O(P_WARM,100), O(P_BRIGHT,30), END } },
/* BANK G - FUNK, SLAP & ELECTRO */
{ "P-FUNK RUBBER", 11, { END } },
{ "SYNTH SLAP POP", 11, { O(P_O1W,13), O(P_AD,32), END } },
{ "ITALO OCTAVE BASS", 15, { O(P_AD,56), O(P_AS,46), O(P_O1W,0), O(P_O2W,0), O(P_O2SEMI,12), O(P_OMIX,40), O(P_LEVEL,72), END } },
{ "ELECTRO BOOGIE", 11, { O(P_O1W,4), O(P_RESO,45), END } },
{ "DAFT FILTER BASS", 11, { O(P_L1W,LW_SINE), O(P_L1SYNC,6), O(P_L1AMT,40), O(P_L1DEST,LD_CUT1), O(P_AS,90), END } },
{ "TALKBOX FORMANT", 11, { O(P_O1W,10), O(P_F2TYPE,F2_LP), O(P_F2CUT,74), O(P_L1W,LW_SMOOTH), O(P_L1RATE,50), O(P_L1AMT,28), O(P_L1DEST,LD_CUT2), O(P_SUBLVL,75), O(P_LEVEL,72), END } },
{ "CLAV-BASS HYBRID", 11, { O(P_O1W,13), O(P_O2W,2), O(P_OMIX,30), END } },
{ "SYNCOPATED SNAP", 11, { O(P_AD,22), O(P_FD,34), O(P_BRIGHT,48), END } },
/* BANK H - MODERN CLUB & INDUSTRIAL */
{ "RUMBLE TECHNO BASS", 13, { END } },
{ "PEAK-TIME SAW", 13, { O(P_O2W,0), O(P_O2FINE,9), O(P_CUT,62), END } },
{ "PSY ROLLING 16TH", 13, { O(P_FD,28), O(P_AD,28), O(P_RESO,55), O(P_FENV,48), END } },
{ "EBM INDUSTRIAL", 14, { END } },
{ "SYNTHWAVE 1984", 15, { END } },
{ "DARKWAVE PULSE", 3, { O(P_O1W,5), O(P_CUT,48), O(P_WARM,60), END } },
{ "ACID HOUSE JACK", 4, { O(P_O1W,0), O(P_AD,50), O(P_AS,70), END } },
{ "SUBMATRIX SIGNATURE", 0, { O(P_O2W,1), O(P_OMIX,35), O(P_PHAMT,56), O(P_L1W,LW_TRI), O(P_L1RATE,30), O(P_L1AMT,14), O(P_L1DEST,LD_CUT2), END } }
};

static const char *const k_bank_names[SMX_NUM_BANKS] = {
    "SUBTRACTOR CLASSICS", "MOOG & ANALOG FAT", "ACID & 303 SQUELCH", "FM SOLID & LATELY",
    "REESE & NEURO", "808 & SUB WEIGHT", "FUNK SLAP & ELECTRO", "MODERN CLUB & IND"
};

const char *smx_preset_name(uint8_t idx) { return k_presets[idx % SMX_PRESETS].name; }
const char *smx_bank_name(uint8_t bank) { return k_bank_names[bank % SMX_NUM_BANKS]; }

static void apply_kv(smx_patch_t *p, const kv_t *kv)
{
    for (; kv->p < P_COUNT; ++kv) p->v[kv->p] = kv->v;
}

void smx_preset_get(uint8_t idx, smx_patch_t *out)
{
    const preset_def_t *d = &k_presets[idx % SMX_PRESETS];
    memset(out, 0, sizeof(*out));
    for (uint32_t i = 0u; i < P_COUNT; ++i) out->v[i] = k_base[i];
    apply_kv(out, k_arch[d->arch]);
    apply_kv(out, d->o);
    uint32_t n = 0u;
    while (d->name[n] && n < sizeof(out->name) - 1u) { out->name[n] = d->name[n]; ++n; }
    out->name[n] = '\0';
}

/* ------------------------------------------------------------ micro-variation */
static const struct { uint8_t p; uint8_t pct; } k_mut[] = {
    { P_CUT, 10 }, { P_RESO, 8 }, { P_PHAMT, 12 }, { P_FENV, 8 }, { P_FDRV, 10 }, { P_F2CUT, 8 }, { P_WARM, 10 },
    { P_CONTOUR, 10 }, { P_BRIGHT, 10 }, { P_DRIVE, 8 }, { P_AD, 10 }, { P_FD, 10 }, { P_FS, 8 }, { P_OMIX, 6 },
    { P_FM, 8 }, { P_MAMT, 8 }, { P_L1AMT, 8 }, { P_L1RATE, 8 }, { P_SUBLVL, 5 }
};

void smx_patch_mutate(smx_patch_t *p, uint32_t *rng, uint8_t amount_pct)
{
    if (amount_pct > 100u) amount_pct = 100u;
    smx_patch_t orig = *p;
    for (uint32_t i = 0u; i < sizeof(k_mut) / sizeof(k_mut[0]); ++i) {
        uint8_t id = k_mut[i].p;
        int lo = smx_param_desc[id].min, hi = smx_param_desc[id].max;
        float span = (float)(hi - lo);
        float d = (smx_rng_f(rng) * 2.0f - 1.0f) * span * (float)k_mut[i].pct * 0.01f * (float)amount_pct * 0.01f;
        int nv = smx_clampi((int)((float)p->v[id] + d), lo, hi);
        p->v[id] = (int8_t)nv;
    }
    /* the fundamental must stay present: never lose more than 10% of the sub */
    int sub_floor = (orig.v[P_SUBLVL] * 9) / 10;
    if (p->v[P_SUBLVL] < sub_floor) p->v[P_SUBLVL] = (int8_t)sub_floor;
    if (p->v[P_CUT] < 14) p->v[P_CUT] = 14;
    if (p->v[P_RESO] > 118 && orig.v[P_RESO] <= 118) p->v[P_RESO] = 118;
    if (p->v[P_AA] > orig.v[P_AA] + 6) p->v[P_AA] = (int8_t)(orig.v[P_AA] + 6);   /* keep the punch */
    /* sometimes swap to a neighbouring wave of the same family */
    if (smx_rng_f(rng) < 0.25f * (float)amount_pct * 0.01f) {
        int w = p->v[P_O1W];
        p->v[P_O1W] = (int8_t)((w & ~7) | (int)smx_rng_range(rng, 8u));
    }
    p->v[P_O2FINE] = (int8_t)smx_clampi(p->v[P_O2FINE] + (int)((smx_rng_f(rng) * 2.0f - 1.0f) * 4.0f * (float)amount_pct * 0.01f), -50, 50);
    p->v[P_LEVEL] = orig.v[P_LEVEL];
}

void smx_patch_randomize(smx_patch_t *p, uint32_t *rng)
{
    uint8_t idx = (uint8_t)smx_rng_range(rng, SMX_PRESETS);
    smx_preset_get(idx, p);
    smx_patch_mutate(p, rng, 45u);
}

/* ------------------------------------------------------------ patterns */
void smx_pattern_clear(smx_pattern_t *p)
{
    memset(p, 0, sizeof(*p));
    p->length = 16u; p->res = SMX_RES_16TH; p->swing = 50u; p->preset = 0xFFu;
    for (uint32_t i = 0u; i < SMX_STEPS; ++i) { p->steps[i].note = 33u; p->steps[i].gate = 62u; p->steps[i].vel = 100u; p->steps[i].cv = 64u; }
}

static int parse_note(const char *s, const char **end)
{
    int semi;
    switch (*s) {
    case 'C': semi = 0; break; case 'D': semi = 2; break; case 'E': semi = 4; break; case 'F': semi = 5; break;
    case 'G': semi = 7; break; case 'A': semi = 9; break; case 'B': semi = 11; break; default: return -1;
    }
    ++s;
    if (*s == '#') { semi++; ++s; } else if (*s == 'b') { semi--; ++s; }
    if (*s < '0' || *s > '8') return -1;
    int oct = *s - '0';
    *end = s + 1;
    return (oct + 1) * 12 + semi;
}

void smx_pattern_from_text(smx_pattern_t *p, const char *text)
{
    uint32_t n = 0u;
    uint8_t last_note = 33u;
    while (*text && n < SMX_STEPS) {
        while (*text == ' ' || *text == '|' || *text == '\t' || *text == '\n') ++text;
        if (!*text) break;
        smx_step_t *st = &p->steps[n];
        if (*text == '.') { st->flags = 0u; ++text; }
        else if (*text == '=') {
            st->flags = SMX_SF_ACTIVE | SMX_SF_TIE; st->note = last_note; st->gate = 95u; st->vel = 100u; ++text;
        } else {
            const char *e = text;
            int nt = parse_note(text, &e);
            if (nt < 0) { ++text; continue; }
            st->note = (uint8_t)nt; last_note = (uint8_t)nt;
            st->flags = SMX_SF_ACTIVE; st->gate = 62u; st->vel = 100u;
            text = e;
            while (*text == '*' || *text == '>' || *text == '\'' || *text == '_') {
                if (*text == '*') { st->flags |= SMX_SF_ACCENT; st->vel = 122u; }
                else if (*text == '>') st->flags |= SMX_SF_SLIDE;
                else if (*text == '\'') st->gate = 30u;
                else st->gate = 98u;
                ++text;
            }
        }
        ++n;
    }
    p->used = 1u;
}

typedef struct {
    const char *name; uint8_t len, res, swing, cv_dest, cv_shape, cv_smooth, preset, bpm; const char *text;
} fpat_t;

static const fpat_t k_fpat[SMX_NUM_FACTORY_PATTERNS] = {
 { "OCTAVE PUMP", 32, SMX_RES_16TH, 52, SMX_CV_CUTOFF, 1, 1, 8, 122,
   "A1' . A2' . A1' . A2' . A1' . A2' . A1' . A2' . F1' . F2' . F1' . F2' . G1' . G2' . G1' . G2' ." },
 { "ROLLING 16TH", 16, SMX_RES_16TH, 50, SMX_CV_CUTOFF, 5, 0, 56, 132,
   "E1 E1 E1* E1 E1 E1 E1* E1 E1 E1 E1* E1 E1 G1 G1* E1" },
 { "ACID 303", 16, SMX_RES_16TH, 54, SMX_CV_CUTOFF, 5, 0, 16, 130,
   "A1 A1* . A2> A1 . C2> A1 . A1* G1 . A1> E2* . G1" },
 { "ELECTRO FUNK", 16, SMX_RES_16TH, 58, SMX_CV_CONTOUR, 5, 0, 51, 108,
   "E1' . . E1' . G1' . A1* . . E2' . D2* . E1' ." },
 { "BOOM BAP SUB", 16, SMX_RES_16TH, 60, SMX_CV_OFF, 0, 0, 45, 88,
   "A1_ = = = . . . . A1 . . . D2 . C2 ." },
 { "808 HALF TIME", 32, SMX_RES_16TH, 50, SMX_CV_WARM, 3, 1, 40, 70,
   "A1_ = = = = = = = . . . . A1_ A2> = = G1_ = = = = = . . E1_ = = = = = = =" },
 { "DUB ONE DROP", 16, SMX_RES_16TH, 56, SMX_CV_OFF, 0, 0, 43, 72,
   ". . . . . . . . D2_ = = = = . A1' ." },
 { "UKG DONK", 16, SMX_RES_16TH, 64, SMX_CV_CONTOUR, 5, 0, 29, 130,
   "A1 . . A2* . . A1 . . A1 C2* . . D2 . G1" },
 { "NEURO SUSTAIN", 32, SMX_RES_16TH, 50, SMX_CV_PHASE, 3, 1, 34, 140,
   "E1_ = = = = = = = = = = = = = = = G1_ = = = = = = = F1_ = = = = = = =" },
 { "ARP DRIVER", 8, SMX_RES_16TH, 50, SMX_CV_CUTOFF, 1, 1, 57, 126,
   "A1 A2 E2 A2 A1 A2 G2 E2" },
 { "SYNTHWAVE PULSE", 16, SMX_RES_8TH, 50, SMX_CV_CUTOFF, 3, 1, 60, 100,
   "A1 A1 A1 A1 F1 F1 F1 F1 C2 C2 C2 C2 G1 G1 G1 G1" },
 { "FUNK SLAP", 16, SMX_RES_16TH, 58, SMX_CV_CUTOFF, 5, 0, 49, 104,
   "E1' . E2'* . . E1' . G1' A1'* . . E2' . D2'* . ." },
 { "PSY GALLOP", 16, SMX_RES_16TH, 50, SMX_CV_CUTOFF, 1, 1, 58, 142,
   ". A1 A1 A1 . A1 A1 A1 . A1 A1 A1 . A1 A1 A1*" },
 { "TRAP SLIDE 64", 64, SMX_RES_16TH, 50, SMX_CV_WARM, 1, 1, 41, 140,
   "A1_ = = = = = = = . . . . . . A2> = G1_ = = = = = . . . . G1_ = = = . . F1_ = = = = = = = . . . . A1_ = = = E1_ = = = = = = = = = = = G2> = = =" },
 { "DNB ROLLER", 32, SMX_RES_16TH, 50, SMX_CV_CUTOFF, 3, 1, 35, 174,
   "E1_ = . . . . E2 . . . E1 . . . G1 . E1_ = . . . . E2 . . . A1 . . . G1 ." },
 { "ACID HOUSE JACK", 16, SMX_RES_16TH, 54, SMX_CV_CUTOFF, 5, 0, 62, 124,
   "C2 . C2 . C3* . C2 G1> . C2 . D#2> . C2 . ." }
};

const char *smx_factory_pattern_name(uint8_t idx) { return k_fpat[idx % SMX_NUM_FACTORY_PATTERNS].name; }
uint8_t smx_factory_pattern_preset(uint8_t idx) { return k_fpat[idx % SMX_NUM_FACTORY_PATTERNS].preset; }
uint8_t smx_factory_pattern_bpm(uint8_t idx) { return k_fpat[idx % SMX_NUM_FACTORY_PATTERNS].bpm; }

void smx_factory_pattern_get(uint8_t idx, smx_pattern_t *out)
{
    const fpat_t *f = &k_fpat[idx % SMX_NUM_FACTORY_PATTERNS];
    smx_pattern_clear(out);
    for (uint32_t i = 0u; i < SMX_STEPS; ++i) out->steps[i].flags = 0u;
    out->length = f->len; out->res = f->res; out->swing = f->swing;
    out->cv_dest = f->cv_dest; out->cv_smooth = f->cv_smooth; out->preset = f->preset;
    smx_pattern_from_text(out, f->text);
    for (uint32_t i = 0u; i < f->len; ++i) {
        float t = (float)i / (float)f->len;
        float cv;
        switch (f->cv_shape) {
        case 1: cv = 30.0f + 90.0f * t; break;
        case 2: cv = 30.0f + 90.0f * (float)(i & 15u) * (1.0f / 15.0f); break;
        case 3: cv = 64.0f + 56.0f * smx_sin_tab[(uint32_t)(t * 256.0f) & 255u]; break;
        case 4: cv = ((i & 3u) < 2u) ? 100.0f : 40.0f; break;
        case 5: cv = (out->steps[i].flags & SMX_SF_ACCENT) ? 118.0f : 52.0f; break;
        default: cv = 64.0f; break;
        }
        out->steps[i].cv = (uint8_t)smx_clampf(cv, 0.0f, 127.0f);
    }
}

static const char *const k_gen_style_names[8] = {
    "ACID", "PUMP", "ROLL", "FUNK", "808", "NEURO", "DUB", "EBM"
};

const char *smx_bass_gen_style_name(uint8_t style)
{
    return k_gen_style_names[style & 7u];
}

void smx_pattern_generate_bass(smx_pattern_t *p, uint32_t *rng, uint8_t *out_style, uint8_t *out_root)
{
    if (!p || !rng) return;
    /* Preserve current valid loop length (8/16/32/64); default to 16 if unset */
    uint8_t len = p->length;
    if (len != 8u && len != 16u && len != 32u && len != 64u) len = 16u;

    /* Heavy bass root pool (E1..D2) & 4 dark/groovy bass scales */
    static const uint8_t k_roots[10] = { 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 38u };
    static const uint8_t k_scales[4][7] = {
        { 0u, 2u, 3u, 5u, 7u, 8u, 10u }, /* Natural Minor */
        { 0u, 1u, 3u, 5u, 7u, 8u, 10u }, /* Phrygian (Acid/Trap/Industrial) */
        { 0u, 3u, 5u, 7u, 10u, 12u, 15u }, /* Minor Pentatonic (Funk/808/Dub) */
        { 0u, 2u, 3u, 5u, 7u, 9u, 10u }  /* Dorian (Club/Electro) */
    };
    /* Rhythmic groove templates (16-step bitmasks per style, 2 variants each) */
    static const uint16_t k_masks[8][2] = {
        { 0xDDBBu, 0xF5B7u }, /* 0 ACID: syncopated 16ths with breathing gaps */
        { 0x5555u, 0xFFFFu }, /* 1 PUMP: driving 8ths / pumping 16ths */
        { 0xFFFFu, 0xEEEEu }, /* 2 ROLL: rolling 16ths / psy gallop */
        { 0x52D9u, 0x9AD5u }, /* 3 FUNK: crisp electro/slap syncopation */
        { 0x4401u, 0x2081u }, /* 4 808 : heavy sub anchors + slide hits */
        { 0x4841u, 0x8421u }, /* 5 NEURO: syncopated roller hits (extended w/ ties) */
        { 0x4901u, 0x4411u }, /* 6 DUB : heavy sub anchor + one-drop pocket */
        { 0xBBDBu, 0xF7D5u }  /* 7 EBM : driving dark industrial pulse */
    };

    uint8_t style = (uint8_t)smx_rng_range(rng, 8u);
    uint8_t root  = k_roots[smx_rng_range(rng, 10u)];
    uint8_t sc_id = (style == 0u || style == 7u) ? 1u :
                    ((style == 3u || style == 4u || style == 6u) ? 2u : (uint8_t)smx_rng_range(rng, 4u));
    const uint8_t *sc = k_scales[sc_id];
    uint16_t mask = k_masks[style][smx_rng_range(rng, 2u)];

    smx_pattern_clear(p);
    for (uint32_t i = 0u; i < SMX_STEPS; ++i) p->steps[i].flags = 0u;
    p->length = len;
    p->res = SMX_RES_16TH;
    p->preset = 0xFFu; /* Keep user's current selected bass timbre */

    /* Style-authentic swing & Matrix CV lane routing */
    switch (style) {
    case 0u: p->swing = (uint8_t)(52u + smx_rng_range(rng, 5u)); p->cv_dest = SMX_CV_CUTOFF;  p->cv_smooth = 0u; break;
    case 1u: p->swing = (uint8_t)(50u + smx_rng_range(rng, 3u)); p->cv_dest = SMX_CV_CUTOFF;  p->cv_smooth = 1u; break;
    case 2u: p->swing = 50u;                                     p->cv_dest = SMX_CV_CUTOFF;  p->cv_smooth = 1u; break;
    case 3u: p->swing = (uint8_t)(57u + smx_rng_range(rng, 6u)); p->cv_dest = SMX_CV_CONTOUR; p->cv_smooth = 0u; break;
    case 4u: p->swing = 50u;                                     p->cv_dest = SMX_CV_WARM;    p->cv_smooth = 1u; break;
    case 5u: p->swing = 50u;                                     p->cv_dest = SMX_CV_PHASE;   p->cv_smooth = 1u; break;
    case 6u: p->swing = (uint8_t)(55u + smx_rng_range(rng, 5u)); p->cv_dest = SMX_CV_CUTOFF;  p->cv_smooth = 1u; break;
    default: p->swing = (uint8_t)(50u + smx_rng_range(rng, 4u)); p->cv_dest = SMX_CV_CUTOFF;  p->cv_smooth = 0u; break;
    }

    /* Bar harmonic offsets for 32/64-step phrasing (I -> I -> bVI -> bVII or I -> bIII -> IV -> bVII) */
    static const int8_t k_progs[3][4] = {
        { 0, 0, -4, -2 },
        { 0, 3,  5, -2 },
        { 0, 0,  5,  7 }
    };
    const int8_t *prog = k_progs[smx_rng_range(rng, 3u)];
    uint8_t bars = (uint8_t)(len / 16u);
    if (bars == 0u) bars = 1u;

    /* Compose a catchy 1-bar motif (16 steps), then develop across bars with A / A' / Turnaround */
    uint8_t motif_note[16];
    uint8_t motif_flags[16];
    uint8_t motif_gate[16];
    for (uint8_t i = 0u; i < 16u; ++i) {
        bool hit = ((mask >> i) & 1u) != 0u;
        /* Add subtle rhythmic personality while protecting beat-1 anchor */
        if (i == 0u && (style != 6u || len == 8u)) hit = true;
        else if (i > 0u && style != 1u && style != 2u && smx_rng_range(rng, 10u) == 0u) hit = !hit;

        if (!hit) {
            motif_note[i] = root;
            motif_flags[i] = 0u;
            motif_gate[i] = 55u;
            continue;
        }

        uint8_t note = root;
        uint8_t fl = SMX_SF_ACTIVE;
        uint8_t gt = 62u;

        if (style == 1u) { /* Octave Pump */
            note = (uint8_t)(root + ((i & 2u) ? 12u : 0u));
            gt = 52u;
            if ((i & 3u) == 2u) fl |= SMX_SF_ACCENT;
        } else if (style == 2u) { /* Rolling 16th */
            note = (i >= 13u) ? (uint8_t)(root + sc[smx_rng_range(rng, 4u)]) : root;
            gt = 58u;
            if ((i & 3u) == 2u || i == 15u) fl |= SMX_SF_ACCENT;
        } else if (style == 4u || style == 5u) { /* 808 Glide / Neuro Sustainer */
            uint8_t deg = (i == 0u) ? 0u : (uint8_t)smx_rng_range(rng, 5u);
            note = (uint8_t)(root + sc[deg]);
            if (i >= 10u && smx_rng_range(rng, 2u) == 0u) {
                note = (uint8_t)(root + 12u + (smx_rng_range(rng, 2u) ? 0u : 7u));
                fl |= SMX_SF_SLIDE | SMX_SF_ACCENT;
            }
            gt = 96u;
        } else { /* Acid, Funk, Dub, EBM */
            uint32_t r = smx_rng_range(rng, 100u);
            if (i == 0u || r < 42u)      note = root;
            else if (r < 64u)            note = (uint8_t)(root + 12u);
            else                         note = (uint8_t)(root + sc[1u + smx_rng_range(rng, 5u)]);

            if (style == 3u) { /* Funk staccato */
                gt = (uint8_t)(34u + smx_rng_range(rng, 20u));
                if (note >= root + 12u || i == 7u || i == 14u) fl |= SMX_SF_ACCENT;
            } else if (style == 6u) { /* Dub deep pocket */
                gt = 88u;
                if (i == 8u) fl |= SMX_SF_ACCENT;
            } else { /* Acid / EBM */
                gt = (uint8_t)(48u + smx_rng_range(rng, 28u));
                if (smx_rng_range(rng, 4u) == 0u) fl |= SMX_SF_ACCENT;
                if (i > 0u && (motif_flags[i - 1u] & SMX_SF_ACTIVE) && smx_rng_range(rng, 4u) == 0u) {
                    fl |= SMX_SF_SLIDE;
                    gt = 90u;
                }
            }
        }
        motif_note[i]  = (uint8_t)smx_clampi((int)note, 24, 62);
        motif_flags[i] = fl;
        motif_gate[i]  = gt;
    }

    /* Expand motif across the full loop (8, 16, 32, or 64 steps) with bar development & turnaround */
    for (uint8_t s = 0u; s < len; ++s) {
        uint8_t bar = (uint8_t)(s / 16u);
        uint8_t pos = (uint8_t)(s & 15u);
        smx_step_t *st = &p->steps[s];
        int8_t tr = (bars > 1u) ? prog[bar & 3u] : 0;

        st->flags = motif_flags[pos];
        st->note  = (uint8_t)smx_clampi((int)motif_note[pos] + (int)tr, 24, 64);
        st->gate  = motif_gate[pos];
        st->vel   = (st->flags & SMX_SF_ACCENT) ? 122u : 102u;

        /* Sustain ties for 808 / Neuro / Dub between hits */
        if (!(st->flags & SMX_SF_ACTIVE) && (style == 4u || style == 5u || style == 6u) && s > 0u) {
            const smx_step_t *prev = &p->steps[s - 1u];
            bool keep = (style == 5u) ? ((pos & 7u) < 6u) : ((pos & 7u) < 5u);
            if ((prev->flags & SMX_SF_ACTIVE) && keep) {
                st->flags = SMX_SF_ACTIVE | SMX_SF_TIE;
                st->note  = prev->note;
                st->gate  = 96u;
                st->vel   = 100u;
            }
        }

        /* Turnaround fill on last 2 steps of the entire loop for strong forward pull */
        if (s >= len - 2u && len >= 8u) {
            if (s == len - 2u && smx_rng_range(rng, 2u) == 0u) {
                st->flags = SMX_SF_ACTIVE | SMX_SF_ACCENT;
                st->note  = (uint8_t)smx_clampi((int)root + (int)sc[5u], 24, 64);
                st->gate  = 70u;
                st->vel   = 120u;
            } else if (s == len - 1u) {
                st->flags = SMX_SF_ACTIVE | ((p->steps[s - 1u].flags & SMX_SF_ACTIVE) ? SMX_SF_SLIDE : 0u);
                st->note  = (uint8_t)smx_clampi((int)root + (int)sc[6u], 24, 64);
                st->gate  = 64u;
                st->vel   = 112u;
            }
        }

        /* Expressive Matrix CV Curve matching the bassline groove */
        float t = (float)s / (float)len;
        float cv;
        if (p->cv_smooth) {
            cv = 64.0f + 48.0f * smx_sin_tab[(uint32_t)(t * 256.0f) & 255u];
        } else {
            cv = (st->flags & SMX_SF_ACCENT) ? 116.0f : (44.0f + 42.0f * t);
        }
        st->cv = (uint8_t)smx_clampf(cv, 12.0f, 124.0f);
    }

    p->used = 1u;
    if (out_style) *out_style = style;
    if (out_root)  *out_root  = root;
}

void smx_default_stack(smx_stack_entry_t *st, uint8_t *count)
{
    memset(st, 0, sizeof(smx_stack_entry_t) * SMX_STACK_MAX);
    st[0].slot = 0u; st[0].repeats = 2u; st[0].transpose = 0;
    st[1].slot = 1u; st[1].repeats = 2u; st[1].transpose = 0;
    st[2].slot = 2u; st[2].repeats = 2u; st[2].transpose = 0;
    st[3].slot = 3u; st[3].repeats = 1u; st[3].transpose = 0;
    *count = 4u;
}

void smx_default_global(smx_global_t *g)
{
    memset(g, 0, sizeof(*g));
    g->bpm = 122u; g->speaker_mode = 0u; g->midi_ch = 0u; g->sync = 0u;
    g->preset = 0u; g->slot = 0u; g->stack_mode = SMX_STACK_OFF; g->stack_count = 4u; g->oct = 0; g->user_patch = 0xFFu;
    g->fx.scr_algo = 0u; g->fx.scr_drive = 30u; g->fx.scr_tone = 70u; g->fx.scr_mix = 28u;
    g->fx.cho_rate = 30u; g->fx.cho_depth = 40u; g->fx.cho_mix = 0u;
    g->fx.dly_div = 2u; g->fx.dly_fb = 35u; g->fx.dly_pp = 1u; g->fx.dly_mix = 0u;
    g->fx.rev_decay = 40u; g->fx.rev_damp = 55u; g->fx.rev_mix = 0u;
    g->arp.on = 0u; g->arp.mode = ARP_UP; g->arp.octaves = 2u; g->arp.rate = 3u; g->arp.gate = 60u; g->arp.latch = 0u;
    smx_preset_get(0u, &g->patch);
}
