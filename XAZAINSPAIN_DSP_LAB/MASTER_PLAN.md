# MASTER PLAN — XAZAINSPAIN DSP LAB

Fases por plugin: INVESTIGACIÓN → DISEÑO MATEMÁTICO → IMPLEMENTACIÓN → COMPILACIÓN → PRUEBAS → OPTIMIZACIÓN → VALIDACIÓN → DOCUMENTACIÓN → EMPAQUETADO.
Regla: no se pasa al siguiente plugin con errores críticos abiertos en el anterior.

| # | Proyecto | Catálogo | Carpeta | Estado |
|---|---|---|---|---|
| 1 | XazaDSP Core | — | 00_CORE | **1.2.0 — validado (Linux), CI Win/mac** |
| 2 | XAZA Precision Clip | 039 (+040–044 como referencias) | 05_CLIPPERS/XAZA_039_PrecisionClip | **1.0.0 — validado en Linux; falta prueba en DAW Windows** |
| 3 | XAZA Precision EQ | 001 (+002–005, 010) | 01_EQUALIZERS/XAZA_001_PrecisionEQ | **1.5.1 (24 bandas, dinámicas, modo Resonance, seguimiento de armónicos) — validado en Linux; falta prueba en DAW y fase lineal** |
| 4 | XAZA True Peak Limiter | 045 (+046–052) | 06_LIMITERS/XAZA_045_TruePeakLimiter | **1.0.0 — validado en Linux; falta prueba en DAW** |
| 5 | XAZA Transparent Comp | 011 (+015) | 02_COMPRESSORS/XAZA_011_TransparentComp | **1.0.0 — validado en Linux; falta prueba en DAW** |
| 6 | XAZA Multiband Saturator | 031 (+029, 038) | 04_SATURATION/XAZA_031_MultibandSaturator | **1.0.0 — validado en Linux; falta prueba en DAW** |
| 7 | XAZA Loudness Analyzer | 058 (+057, 059) | 08_ANALYSIS/XAZA_058_LoudnessAnalyzer | **1.0.0 — validado en Linux (EBU 3341/3342); falta prueba en DAW** |
| 8 | XAZA Mid Side | 055 (+053, 054, 056) | 07_STEREO/XAZA_055_MidSide | **1.0.0 — validado en Linux; falta prueba en DAW** |
| 9 | XAZA Multiband Comp | 025 (+019) | 02_COMPRESSORS/XAZA_025_MultibandComp | **1.0.0 — validado en Linux; falta prueba en DAW** |
| 10 | XAZA Resonance Suppressor | 021 (+028) | 03_SPECTRAL/XAZA_021_ResonanceSuppressor | **1.0.0 — validado en Linux; falta prueba en DAW** |
| 11 | XAZA Tonal Balance | 022 | 03_SPECTRAL/XAZA_022_TonalBalance | **1.0.0 — validado en Linux; falta prueba en DAW** |
| 12 | XAZA Transient Shaper | 023 | 03_SPECTRAL/XAZA_023_TransientShaper | **1.0.0 — validado en Linux; falta prueba en DAW** (adelantado a 10–11) |
| 13 | Resto del catálogo (003–009, 012–014, 016–020, 024, 026–027, 029–038, 053–075; lista en CATALOGUE.md) | | | compresión 011–020 completa; 002 Phase EQ, 003 Step EQ, 004 Dynamic EQ, 005 Prototype EQ, 006 Tone EQ, 007 Parallel EQ, 008 Program EQ, 009 Air EQ y 010 Parallel Dyn EQ 1.0.0 (ecualización 001–010 completa); 029 Harmonic Generator 1.0.0; 030 Tube Stage MS 1.0.0; 032 Twin Drive 1.0.0; 033 Tape Stage 1.0.0; 034 Iron Stage 1.0.0; 035 Character Drive 1.0.0; 036 Multitrack Tape 1.0.0; 037 Loudness Curve 1.0.0; 038 Band Enhancer 1.0.0 (saturación 029–038 completa); 040 Knee Clip 1.0.0; 041 Curve Clip 1.0.0; 042 Morph Clip 1.0.0; 043 Multiband Clip 1.0.0; 044 Zero Clip 1.0.0 (clipping 039–044 completo); 046 Multiband Limiter 1.0.0; 047 Stage Limiter 1.0.0; 048 Band Maximizer 1.0.0; 049 Target Maximizer 1.0.0; 050 Easy Maximizer 1.0.0; 051 Finish Limiter 1.0.0; 052 Mode Limiter 1.0.0 (limitación 045–052 completa); 060 Monitor Calibrator 1.0.0 (medición 057–060 completa); 061 Pitch Corrector 1.0.0; 062 Note Editor 1.0.0; 063 Vocal Aligner 1.0.0; 064 Vocal Matcher 1.0.0; 065 Audio Repair 1.0.0; 066 Classic Reverb 1.0.0; 067 Dense Reverb 1.0.0; 068 Echo Delay 1.0.0; 069 Detune Widener 1.0.0; 070 Plate Reverb 1.0.0; 071 Vintage Verb 1.0.0; 072 Vocal Leveler 1.0.0; 073 Bucket Delay 1.0.0; 074 Design Reverb 1.0.0; 075 Air Exciter 1.0.0; 076 Master Suite 1.0.0; catálogo completo |
| 14 | Suite integral de mastering | 076 | 10_MASTERING_SUITE | hecho: 076 Master Suite 1.0.0 |

Proyectos de investigación de alto riesgo (se tratan aparte, sin promesas de equivalencia): 021 Soothe2, 022 Gullfoss, 062 Melodyne, 064 Revoice Pro, 065 iZotope RX.
Nota: la colección XAZA existente (20 plugins de mastering + 13 de mezcla en `plugins/`) ya cubre parte de estas funciones; cada proyecto del laboratorio debe partir de esos algoritmos auditados y portarlos a XazaDSP Core en lugar de empezar de cero.
