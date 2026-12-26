/* test_settings_keep.c - the running game must not undo what the launcher writes to wzm_settings.ini meanwhile
 * (Luka 2026-12-19: beta channel gone after a PC restart). Built and run by test_beta_unlock.sh; needs no game. */
#include "../../runtime/settings.c"
static int fails; static char buf[8192];
static const char *slurp(void) { FILE *f = fopen("wzm_settings.ini", "rb"); size_t n = f ? fread(buf, 1, sizeof buf - 1, f) : 0; if (f) fclose(f); buf[n] = 0; return buf; }
static void put(const char *t) { FILE *f = fopen("wzm_settings.ini", "wb"); fputs(t, f); fclose(f); }
static void ok(int c, const char *m) { printf("%s %s\n", c ? "ok  " : "FAIL", m); if (!c) { fails++; printf("--- file:\n%s---\n", slurp()); } }
static int has(const char *line) { char t[256]; snprintf(t, sizeof t, "\n%s", line); const char *p = strstr(slurp(), t); size_t n = strlen(t); return p && (p[n] == '\r' || p[n] == '\n' || !p[n]); }
int main(void) {
    put("; my notes\r\n[launcher]\r\nchannel=stable\r\noffline=1\r\n[dvars]\r\n00000000000000aa=3\r\n[game]\r\nlast_map=mp_a\r\n");
    ok(!strcmp(rt_setting("launcher", "channel", ""), "stable"), "the game starts while the launcher is on Stable");
    /* the launcher joins the beta and drops a dvar line while the game runs */
    put("; my notes\r\n[launcher]\r\nchannel=beta\r\noffline=1\r\nbeta_unlocked=1\r\n[dvars]\r\n[game]\r\nlast_map=mp_a\r\n");
    rt_setting_set("game", "last_map", "mp_b"); rt_setting_set("stats", "kills", "7"); rt_settings_save();   /* a match starts */
    ok(has("channel=beta") && !has("channel=stable"), "the beta channel stays after the game saved its settings");
    ok(has("beta_unlocked=1"), "the beta entries stay unlocked");
    ok(!has("00000000000000aa=3"), "a line the launcher removed does not come back");
    ok(has("last_map=mp_b") && !has("last_map=mp_a"), "the game's own change is saved");
    ok(has("[stats]") && has("kills=7"), "a new section is saved");
    ok(strstr(slurp(), "; my notes") && has("offline=1"), "comments and other lines are kept");
    /* a value the game saved earlier, changed by the launcher later: the later change wins */
    put("[launcher]\r\nchannel=beta\r\n[game]\r\nlast_map=mp_c\r\nplayer_name=A\r\n");
    rt_setting_set("stats", "kills", "8"); rt_settings_save();
    ok(has("last_map=mp_c"), "a saved value changed by the launcher afterwards is not put back");
    rt_setting_del("game", "player_name"); rt_settings_save(); ok(!has("player_name=A"), "a deleted key is removed");
    put("[game]\r\nplayer_name=B\r\n"); rt_setting_set("stats", "kills", "9"); rt_settings_save();
    ok(has("player_name=B") || !strncmp(slurp(), "[game]\r\nplayer_name=B", 20), "a key deleted once can be written again by the launcher");
    remove("wzm_settings.ini"); rt_setting_set("stats", "kills", "10"); rt_settings_save();
    ok(has("kills=10") && has("last_map=mp_b"), "file gone: everything the game knows is written again");
    printf("%s settings_keep\n", fails ? "FAILED" : "PASSED"); return fails != 0;
}
