/* [winterfog] Dense winter fog on snowy Rebirth Island and Verdansk (Luka, 2026-12-23: "Can you add more dense fog to the winter versions").
 * ONE table for PC and Android, so host and guest see equally far: runtime/winter_maps.inc includes it, tools/android/make_android.py
 * reads the same lines into the bundle (keep one entry per line, plain strings). tests/net/winter_fog_test.py checks both sides.
 * The looks are the game's vision files, changed in memory while the map is there with snow; a name is the FNV-1a 64 of the lower-case
 * field name. A field that a look does not have is added at its end.
 * The engine has two kinds of fog. The new one (fogatmosphericscattering 1, fogstartdist, foghalfplanedistance ...) is NOT drawn on phones
 * (Retroid, 2026-12-23: no change even with start 0, half 300). The older one, with fogatmosphericscattering 0, is: fogcolor, and fogdensity
 * is the distance (game units, 39.4 = 1 m) after which half of the light is gone; 3000 = trees at 100 m fade, hills behind vanish.
 * The light of the fog is an exposure step (each map is lit differently); the sky
 * has its own share of fog, 1 = as much as far away things (more than 1 only gets brighter).
 * The indoor looks get the same fog, else it would vanish when a player steps inside; the looks of the flight and the parachute get
 * less, else nobody could see where to land. */
/* { key, field, { Rebirth, Verdansk, in the air: Rebirth, Verdansk } } */
static const struct WfVal { const char *key, *field, *val[4]; } wf_val[] = {
    { "#x0c7ea1d8fd8e9817e", "fogatmosphericscattering", { "0", "0", "0", "0" } },
    { "#x0ca6b0ce215111184", "fogmaxopacity", { "1", "1", "1", "1" } },
    { "#x0cf652e5815a52db1", "fogdensity", { "1200", "2400", "40000", "60000" } },
    { "#x022792bdc9639852e", "fogcolor", { "0.60 0.65 0.71", "0.60 0.65 0.71", "0.60 0.65 0.71", "0.60 0.65 0.71" } },
    { "#x067f606a2be61bbdf", "fog light", { "19", "17.76", "19", "17.76" } },
    { "#x0572e082af8ff8e1d", "fog share of the sky", { "1", "1", "0.3", "0.3" } },
};
/* { look, 0 Rebirth / 1 Verdansk, 1 = in the air } */
static const struct WfLook { const char *name; int map, air; } wf_look[] = {
    { "vision/mp_mgl_escape4.vision", 0, 0 },
    { "vision/mp_mgl_escape4_infildrop.vision", 0, 1 },
    { "vision/mp_mgl_escape4_infill.vision", 0, 1 },
    { "vision/mp_mgl_escape4_int.vision", 0, 0 },
    { "vision/mp_mgl_escape4_season_lighthouse_int.vision", 0, 0 },
    { "vision/mp_mgl_escape4_season_prison_int.vision", 0, 0 },
    { "vision/mp_mgl_escape4_season_wardenhouse_int.vision", 0, 0 },
    { "vision/mp_br_mgl_outside_circle.vision", 0, 0 },
    { "vision/mp_br_outside_circle(mp_escape4).vision", 0, 0 },
    { "vision/mp_mgl_verdansk.vision", 1, 0 },
    { "vision/mp_mgl_verdansk_infildrop.vision", 1, 1 },
    { "vision/mp_mgl_verdansk_mini_infil.vision", 1, 1 },
    { "vision/mp_donetsk_infil.vision", 1, 1 },
    { "vision/mp_mgl_verdansk_int.vision", 1, 0 },
    { "vision/mp_mgl_verdansk_intext.vision", 1, 0 },
    { "vision/mp_mgl_verdansk_season_hospital_int.vision", 1, 0 },
    { "vision/mp_mgl_verdansk_season_parliament_int.vision", 1, 0 },
    { "vision/mp_mgl_verdansk_season_superstore_int.vision", 1, 0 },
    { "vision/mp_mgl_verdansk_outside_circle.vision", 1, 0 },
    { "vision/mp_br_mgl_outside_circle.vision", 1, 0 },
};
/* Bots do not see the fog. They hold their fire at enemies further away than this (about where a player's outline is gone). */
static const int wf_sight[2] = { 4200, 7000 };
