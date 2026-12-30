"""Regression checks for BO1 menu terminology and nonliteral selector entries."""
import json
from pathlib import Path
import re
import unittest


TEXT = Path(__file__).resolve().parents[2] / "engine" / "text"


def catalog(name):
    return json.loads((TEXT / (name + ".json")).read_text(encoding="utf-8"))


class MenuText(unittest.TestCase):
    def test_match_prompts(self):
        # PC killcam, console use/reload and teammate interactions are
        # separate actions. Only the first two can dismiss the killcam.
        bindings = {
            "MP_PRESS_ACTIVATE_TO_RESPAWN": "activate",
            "MP_PRESS_USERELOAD_TO_RESPAWN": "usereload",
            "PLATFORM_PRESS_TO_RESPAWN": "activate",
            "PLATFORM_PRESS_TO_SPAWN": "activate",
            "MPTIP_TRAINING_GRENADES": "frag",
        }
        for path in TEXT.glob("*.json"):
            table = catalog(path.stem)
            with self.subTest(lang=path.stem):
                for key in ("NEXO_REVIVE_CAPS", "NEXO_MP_CLOSED", "NEXO_LOCAL_START_FAILED"):
                    self.assertTrue(table[key].strip())
                if path.name == "extra.en-US.json":
                    continue
                for key, action in bindings.items():
                    self.assertEqual(re.findall(r"\[\{\+(\w+)\}\]", table[key]), [action], key)
                for key in ("CGAME_YOUREVIVED", "CGAME_YOUWEREREVIVED", "GAME_PLAYER_NEEDS_TO_BE_REVIVED"):
                    self.assertEqual(table[key].count("&&1"), 1, key)
                self.assertNotIn("&&1", table["CGAME_NEEDS_REVIVE"])
                for key, line in table.items():
                    if key.startswith("PLATFORM_") and key.endswith("_GAMBLER"):
                        self.assertEqual(line.count("&&1"), 1, key)
                        self.assertEqual(line.count("[{+reload}]"), 1, key)

    def test_latin_american_match_context(self):
        es = catalog("es-419")
        for key in ("MP_PRESS_ACTIVATE_TO_RESPAWN", "MP_PRESS_USERELOAD_TO_RESPAWN",
                    "PLATFORM_PRESS_TO_RESPAWN"):
            self.assertIn("reaparecer", es[key])
            self.assertNotIn("rescat", es[key])
        self.assertEqual(es["NEXO_REVIVE_CAPS"], "RESCATAR")
        self.assertIn("rescaten", es["CGAME_NEEDS_REVIVE"])
        self.assertIn("granada letal", es["MPTIP_TRAINING_GRENADES"])
        self.assertIn("desactiv", es["PLATFORM_HOLD_TO_DEFUSE_EXPLOSIVES"])
        for key in ("WEAPON_NO_AMMO", "PLATFORM_LOW_AMMO_NO_RELOAD", "MPUI_GIVE_AMMO"):
            self.assertIn("munición", es[key].lower())

    def test_action_and_status_meanings(self):
        es = catalog("es-419")
        expected = {
            "MENU_PLAY_CAPS": "JUGAR", "PLATFORM_BACK": "Atrás", "PLATFORM_CONTINUE": "Continuar",
            "HEAD_CROM": "Banshee", "CUBA_3D_PICKUP": "Recoger",
            "MENU_FILESHARE_DRAW": "EMPATE", "MP_DRAW_CAPS": "EMPATE",
            "MENU_JOIN_SERVER_UNRANKED_CAPS": "SIN RANGO",
            "MENU_FETCH_STATS": "Consultando estadísticas...",
            "MPUI_MUTE_PLAYERS_CAPS": "SILENCIAR JUGADORES",
            "MENU_FILESHARE_RATE_CLIP_ACTION": "Calificar clip",
            "MENU_FREE_LOOK_CAPS": "VISTA LIBRE",
            "MENU_REPORT_USER_CAPS": "REPORTAR JUGADOR",
            "MENU_REPORT_USER_CHEATER_CAPS": "TRAMPAS",
            "MENU_UNMUTE_ERROR": "No se pudo reactivar la voz del jugador.",
            "MPUI_PRIMARY_GRENADE_CAPS": "LETAL",
            "MENU_GAME_STARTING_IN_CAPS": "LA PARTIDA EMPIEZA EN &&1",
        }
        for key, caption in expected.items():
            with self.subTest(key=key):
                self.assertEqual(es[key], caption)
        self.assertEqual(es["MP_KILLSTREAK_N"].count("&&1"), 1)
        wrong = [k for k, v in es.items() if re.search(r"\bpartidos?\b", v, re.I)
                 and k.startswith(("MENU_", "MPUI_", "MP_", "CUSTOM_", "STATS_"))]
        self.assertEqual(wrong, [])

    def test_respawn_is_not_a_rescue(self):
        # These three prompts belong to the dead player. The downed
        # teammate, by contrast, gets both a marker and a feed message.
        phrases = {
            "es-419": "reaparecer", "pt-BR": "reaparecer", "de": "wieder einzusteigen",
            "fr": "réapparaître", "it": "rientrare", "nl": "respawnen",
            "pl": "odrodzić", "tr": "yeniden doğmak", "ru": "возродиться",
            "uk": "відродитися", "ko": "부활", "ja": "リスポーン", "zh-CN": "重生",
        }
        self.assertEqual(catalog("extra.en-US")["NEXO_REVIVE_CAPS"], "REVIVE")
        for lang, phrase in phrases.items():
            with self.subTest(lang=lang):
                t = catalog(lang)
                prompt = t["MP_PRESS_ACTIVATE_TO_RESPAWN"]
                self.assertIn(phrase.casefold(), prompt.casefold())
                self.assertEqual(prompt, t["PLATFORM_PRESS_TO_RESPAWN"])
                self.assertEqual(prompt.count("^3[{+activate}]^7"), 1)
                self.assertEqual(prompt.replace("+activate", "+usereload"),
                                 t["MP_PRESS_USERELOAD_TO_RESPAWN"])
                self.assertNotEqual(prompt, t["MP_PRESS_ACTIVATE_TO_SKIP"])
                self.assertEqual(t["MPTIP_TRAINING_GRENADES"].count("^3[{+frag}]^7"), 1)
                self.assertNotEqual(t["NEXO_REVIVE_CAPS"], "REVIVE")
                self.assertNotIn("&&", t["CGAME_NEEDS_REVIVE"])  # Appended to a live name.
                for key in ("CGAME_YOUREVIVED", "CGAME_YOUWEREREVIVED",
                            "GAME_PLAYER_NEEDS_TO_BE_REVIVED", "GAME_BUTTON_TO_REVIVE_PLAYER"):
                    self.assertEqual(t[key].count("&&1"), 1, key)
                self.assertNotEqual(t["CGAME_YOUREVIVED"], t["CGAME_YOUWEREREVIVED"])
                self.assertEqual(t["MPUI_PERSONAL_BESTS_CAPS"], t["MPUI_AAR_PERSONAL_BESTS_TITLE_CAPS"])
                self.assertEqual(t["MPUI_REVIVES"], t["CGAME_SB_REVIVES"])
                self.assertIn("7", t["MPUI_MY_RECENT_GAMES_DESC"])
        es = catalog("es-419")
        self.assertEqual(es["NEXO_REVIVE_CAPS"], "RESCATAR")
        self.assertIn("para rescatar", es["GAME_BUTTON_TO_REVIVE_PLAYER"])
        self.assertEqual(es["CGAME_NEEDS_REVIVE"], "necesita que lo rescaten.")
        self.assertEqual(es["MPTIP_TRAINING_GRENADES"],
                         "Presiona ^3[{+frag}]^7 para lanzar una granada letal.")
        self.assertIn("últimos 7 días", es["MPUI_MY_RECENT_GAMES_DESC"])

    def test_consistent_hardcore_modes(self):
        es = catalog("es-419")
        modes = dict(CTF="CAPTURE_THE_FLAG", DEM="DEMOLITION", DM="FFA",
                     DOM="DOMINATION", KOTH="HEADQUARTERS", SAB="SABOTAGE",
                     SD="SEARCH_AND_DESTROY", TDM="TEAM_DEATHMATCH")
        for short, board in modes.items():
            with self.subTest(mode=short):
                name = es["MPUI_HC" + short]
                self.assertEqual(es["STATS_TYPE_HC" + short], name)
                self.assertEqual(es["MPUI_HC" + short + "_CAPS"], name.upper())
                self.assertEqual(es[f"MPUI_LB_{board}_HC_CAPS"].split(),
                                 ["&&1", *name.upper().split(), "&&2"])

    def test_isolated_pages(self):
        back = {'es-419': 'Atrás', 'fr': 'Retour', 'de': 'Zurück', 'it': 'Indietro',
                'ru': 'Назад', 'pl': 'Wstecz', 'ko': '뒤로', 'ja': '戻る',
                'pt-BR': 'Voltar', 'tr': 'Geri', 'nl': 'Terug', 'uk': 'Назад', 'zh-CN': '返回'}
        for lang, caption in back.items():
            with self.subTest(lang=lang):
                table = catalog(lang)
                self.assertEqual(table['PLATFORM_BACK'], caption)
                self.assertNotEqual(table['PLATFORM_SAFE_AREA_ADJUST_HORIZONTAL'],
                                    table['PLATFORM_SAFE_AREA_ADJUST_VERTICAL'])
                self.assertNotEqual(table['PLATFORM_DEMO_RATE_SCREENSHOT'],
                                    table['PLATFORM_DEMO_SEERATING'])
                self.assertNotEqual(table['PATCH_SCREENSHOT_PAN'], table['PATCH_SCREENSHOT_ZOOM'])
                for key in ('PATCH_SCREENSHOT_PAN', 'PATCH_SCREENSHOT_ZOOM'):
                    self.assertNotRegex(table[key].lower(), r'\b(left mouse|mouse wheel|to pan|to zoom)\b')
                for key in ('MPUI_PRESTIGE_LB_PURCHASE_CONF', 'MPUI_TOTAL_PRIZE_POOL',
                            'PLATFORM_WAGER_BET', 'PLATFORM_WAGER_DEADBEAT_DESC',
                            'PERKS_CODPOINTSBANK'):
                    self.assertEqual(table[key].count('\x1a'), 1, key)
                    self.assertEqual(table[key].count('&&1'), 1, key)
                for key in ('LOW (SMAA 1x)', 'MEDIUM (SMAA T2x)', 'HIGH (SMAA S2x)', 'ULTRA (SMAA 4x)'):
                    self.assertIn(key[key.index('('):], table['#' + key])

    def test_menu_context(self):
        # These identifiers belong to the same heading in different screens.
        # Translating "after" as a preposition changes its meaning here.
        for path in TEXT.glob("*.json"):
            if path.name == "extra.en-US.json":
                continue
            with self.subTest(lang=path.stem):
                t = catalog(path.stem)
                heading = t["MPUI_AFTER_ACTION_REPORT_CAPS"]
                for k in ("PLATFORM_GAME_SUMMARY_CAP", "PLATFORM_AFTER_ACTION_REPORT_CAPS"):
                    self.assertEqual(t[k], heading)
                self.assertIn("5", t["MPUI_KD_LAST_FIVE_GAMES_CAPS"])
                self.assertIn("1", t["MENU_PRESTIGE_RESET_WARNING2"])
                self.assertEqual(t["MENU_PRESTIGE_RESET_WARNING1"].count("\n\n"), 1)
                self.assertNotEqual(t["MENU_QUIT_NO_SAVE"], t["MENU_RESUMEGAME_NOSAVE"])
                volumes = ["MASTER", "MUSIC", "SFX", "VOICE", "CINEMATICS"]
                for bus in volumes:
                    self.assertEqual(t[f"MENU_{bus}_VOLUME_CAPS"], t[f"PLATFORM_{bus}_VOLUME_CAPS"])
                self.assertEqual(len({t[f"MENU_{bus}_VOLUME_CAPS"] for bus in volumes}), len(volumes))
                self.assertEqual(t["MENU_ZOMBIES_WAVES"], t["MENU_ZOMBIES_WAVES_LEVEL"])
                reasons = {t["MENU_REPORT_USER_" + k + "_CAPS"] for k in
                           ("CHEATER", "BOOSTER", "OFFENSIVE", "OFFENSIVE_EMBLEM")}
                self.assertEqual(len(reasons), 4)
                self.assertNotEqual(t["CUSTOM_RESPAWN_DELAY"], t["CUSTOM_WAVE_RESPAWN_DELAY"])
                self.assertNotEqual(t["PLATFORM_INTEL_PAN"], t["PLATFORM_INTEL_ZOOM"])
                self.assertNotEqual(t["#JOIN BY LINK"], "JOIN BY LINK")

    def test_runtime_aliases(self):
        for lang in ("es-419", "fr", "it", "de", "pl", "pt-BR", "ja", "ko",
                     "nl", "tr", "uk", "ru", "zh-CN"):
            with self.subTest(lang=lang):
                table = catalog(lang)
                # This also labels a 50-unit button in first-time setup.
                # A sentence here was being shrunk to five units in height.
                self.assertNotIn(" ", table["PLATFORM_CONTINUE"].strip())
                self.assertEqual(table["MENU_FILESHARE_RATESCREENSHOT"],
                                 table["MENU_FILESHARE_RATE_SCREENSHOT_ACTION"])
                self.assertEqual(table["MENU_FILESHARE_DRAW"], table["MP_DRAW_CAPS"])
                self.assertEqual(table["MPUI_MUTEPLAYERS"], table["MPUI_MUTE_PLAYERS"])
                labels = [table[f"MENU_CHEATS_NAME{i}"].strip() for i in range(1, 9)]
                self.assertTrue(all(labels))
                self.assertEqual(len(set(labels)), 8)


if __name__ == "__main__":
    unittest.main()
