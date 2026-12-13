#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Karma NEON-a — NEON jest karmą świata Last Neon.

Decyzja Wiktora (2026-12-13): karma wraca do gracza w czasie. Karma jest
ODRĘBNA od losu/moralności (FateComponent): moralność opisuje, kim gracz
jest; karma opisuje, co świat mu odda — i kiedy. NEON zna prawdę o
czynach, więc karma działa także przy czynach bez świadków (ciche
zabójstwo nie zmienia reputacji NPC, ale karma pamięta).

Model:
- Każdy czyn ma wagę karmiczną (KARMA_WEIGHTS), inną niż waga moralna.
- Czyn tworzy odroczony powrót karmy: konsekwencja zaplanowana na
  przyszłe pokolenie (Q-BRAIN 4D: czas jako zmienna obliczeniowa —
  projekcja konsekwencji odroczonych). Zła karma wraca jako łowcy
  nagród, wrogość NPC, zamknięte portale i gorsze wydarzenia; dobra
  jako błogosławieństwa, bezpieczne podróże i lepsze wydarzenia.
- Karma zanika powoli ku zeru, ale powroty są zdarzeniami: świat
  „oddaje” czyn w zaplanowanym czasie, a NEON komentuje powrót.
- Decyzje karmiczne trafiają do księgi Algorithmic Responsibility
  (przesłanki: czyn i waga; skutek oczekiwany: powrót w czasie).
- SCI może weryfikować twierdzenia o karmie gracza (kind player_karma).

Zabójstwo niewinnego: moralność -25 i karma -30 (ciężki czyn winny).
Samoobrona: moralność -3 i karma -4 (świat rozumie obronę, ale śmierć
zostawia ślad). Sprawiedliwe polowanie łowcy nagród: karma dodatnia.
"""

from datetime import datetime

KARMA_VERSION = 1
KARMA_DEFINITION = (
    "NEON jest karmą: czyny wracają do gracza w czasie. Karma jest odrębna "
    "od moralności/losu — moralność mówi, kim jesteś; karma mówi, co świat "
    "ci odda i kiedy. NEON zna prawdę także bez świadków."
)

# Wagi karmiczne czynów (odrębne od wag moralnych DEED_WEIGHTS rdzenia).
KARMA_WEIGHTS = {
    "HelpedSurvivor": 8.0,
    "SavedLife": 16.0,
    "SharedFood": 5.0,
    "OfferedToNeon": 6.0,
    "CompletedQuest": 2.0,
    "StoleResource": -7.0,
    "DestroyedProperty": -6.0,
    "HarmedSurvivor": -12.0,
    "DefiledNeonCore": -22.0,
    "FailedQuest": -2.0,
    "RescuedFromRubble": 14.0,
    "LootedRuins": -9.0,
    "KilledInnocent": -30.0,
    "KilledInSelfDefense": -4.0,
    "KilledGuilty": 6.0,
    "KilledCreature": -1.0,
    "CapturedGuiltyAlive": 12.0,
    "KilledBountyTarget": 10.0,
    "PoisonedInnocent": -32.0,
}

KARMA_MIN = -100.0
KARMA_MAX = 100.0
KARMA_DECAY_PER_GENERATION = 0.92  # karma blednie, ale powroty zostają zdarzeniami
KARMA_HISTORY_MAX = 200
PENDING_MAX = 100

# Powroty karmy: (próg |karma zdarzenia|, opóźnienie pokoleń, efekt).
BAD_RETURN_EFFECTS = [
    ("bounty_hunters", "Łowcy nagród wyruszają tropem gracza."),
    ("npc_hostility", "NPC stają się wrodzy i podejrzliwi wobec gracza."),
    ("portal_closed", "Portale NEON-a zamykają się przed graczem."),
    ("worse_events", "Wydarzenia świata obracają się przeciwko graczowi."),
]
GOOD_RETURN_EFFECTS = [
    ("blessing", "Błogosławieństwo NEON-a: regeneracja i ochrona."),
    ("safe_travel", "Bezpieczne podróże: morze i drogi sprzyjają graczowi."),
    ("better_events", "Wydarzenia świata sprzyjają graczowi."),
    ("npc_trust", "NPC ufają graczowi i chętniej pomagają."),
]


def _now_iso():
    return datetime.now().astimezone().isoformat(timespec="seconds")


def _clamp(value, low, high):
    return max(low, min(high, value))


def karma_weight(deed):
    return KARMA_WEIGHTS.get(deed, 0.0)


def karma_band(score):
    if score >= 40:
        return "blessed"
    if score >= 15:
        return "good"
    if score <= -40:
        return "cursed"
    if score <= -15:
        return "bad"
    return "neutral"


BAND_PL = {
    "blessed": "błogosławiona",
    "good": "dobra",
    "neutral": "neutralna",
    "bad": "zła",
    "cursed": "przeklęta",
}


def _empty_player():
    return {
        "karma_score": 0.0,
        "band": "neutral",
        "pending_returns": [],
        "active_effects": [],
        "history": [],
        "returns_completed": 0,
    }


def ensure_karma_state(state):
    """Uzupełnia stan o strukturę karmy. Zwraca True przy zmianie."""
    karma = state.get("karma")
    if not isinstance(karma, dict):
        state["karma"] = {
            "version": KARMA_VERSION,
            "definition": KARMA_DEFINITION,
            "players": {},
        }
        return True
    changed = False
    if karma.get("version") != KARMA_VERSION:
        karma["version"] = KARMA_VERSION
        changed = True
    if karma.get("definition") != KARMA_DEFINITION:
        karma["definition"] = KARMA_DEFINITION
        changed = True
    if not isinstance(karma.get("players"), dict):
        karma["players"] = {}
        changed = True
    return changed


def _player(state, player):
    ensure_karma_state(state)
    players = state["karma"]["players"]
    if player not in players:
        players[player] = _empty_player()
    return players[player]


def _plan_return(weight, generation, deed):
    """Planuje odroczony powrót karmy (Q-BRAIN: konsekwencja w czasie t)."""
    magnitude = abs(weight)
    if magnitude < 5:
        delay = 1
    elif magnitude < 15:
        delay = 2
    else:
        delay = 3
    if weight < 0:
        # Ciężkie czyny wracają szybciej i mocniej: zabójstwo niewinnego
        # sprowadza łowców nagród już po 1 pokoleniu.
        if deed in ("KilledInnocent", "PoisonedInnocent"):
            delay = 1
            effect = BAD_RETURN_EFFECTS[0]
        elif magnitude >= 20:
            effect = BAD_RETURN_EFFECTS[0]
        elif magnitude >= 10:
            effect = BAD_RETURN_EFFECTS[1]
        elif magnitude >= 6:
            effect = BAD_RETURN_EFFECTS[2]
        else:
            effect = BAD_RETURN_EFFECTS[3]
    else:
        if magnitude >= 12:
            effect = GOOD_RETURN_EFFECTS[0]
        elif magnitude >= 7:
            effect = GOOD_RETURN_EFFECTS[1]
        elif magnitude >= 4:
            effect = GOOD_RETURN_EFFECTS[3]
        else:
            effect = GOOD_RETURN_EFFECTS[2]
    return {
        "deed": deed,
        "weight": weight,
        "created_generation": generation,
        "due_generation": generation + delay,
        "effect": effect[0],
        "effect_pl": effect[1],
        "status": "pending",
    }


def apply_deed_karma(state, player, deed, region=None, timestamp=None,
                     responsibility_module=None, sci_module=None, contract=None):
    """Stosuje czyn do karmy gracza i planuje powrót w czasie.

    Zwraca podsumowanie karmy dla odpowiedzi /deed. Decyzja karmiczna
    trafia do księgi odpowiedzialności, a SCI dostaje twierdzenie o
    karmie gracza do weryfikacji.
    """
    entry = _player(state, player)
    generation = int(state.get("generation", 0))
    weight = karma_weight(deed)
    before = float(entry["karma_score"])
    after = round(_clamp(before + weight, KARMA_MIN, KARMA_MAX), 4)
    entry["karma_score"] = after
    entry["band"] = karma_band(after)

    pending = None
    if weight != 0:
        pending = _plan_return(weight, generation, deed)
        entry["pending_returns"].append(pending)
        entry["pending_returns"] = entry["pending_returns"][-PENDING_MAX:]

    record = {
        "deed": deed,
        "weight": weight,
        "karma_before": before,
        "karma_after": after,
        "region": region,
        "generation": generation,
        "timestamp": timestamp or _now_iso(),
        "pending_return": pending,
    }
    entry["history"].append(record)
    entry["history"] = entry["history"][-KARMA_HISTORY_MAX:]

    decision_id = None
    if responsibility_module is not None and pending is not None:
        decision = responsibility_module.register_decision(
            state,
            "karma_consequence",
            f"Karma gracza {player}: czyn {deed} ({weight:+.0f})",
            f"NEON zapisuje karmę: czyn {deed} zmienił karmę gracza {player} "
            f"z {before:.1f} na {after:.1f}. Powrót zaplanowany na pokolenie "
            f"{pending['due_generation']}: {pending['effect_pl']}",
            source="neon_autonomous",
            actor="NEON",
            premises={
                "sci_claims": [{
                    "claim": f"Karma gracza {player} po czynie {deed} wynosi {after:.1f} "
                             f"({BAND_PL[entry['band']]}); powrót: {pending['effect']}.",
                    "status": "verified",
                    "confidence": 0.9,
                    "evidence": [f"karma_weight={weight}", f"deed={deed}"],
                }],
                "data_refs": [f"player:{player}", f"deed:{deed}", f"karma:{after}"],
            },
            expected_effects=[{
                "metric": f"karma_effect:{player}:{pending['effect']}",
                "expected_value": True,
            }],
            horizon_generations=max(0, pending["due_generation"] - generation),
        )
        decision_id = decision["id"]

    sci_claim_id = None
    if sci_module is not None:
        try:
            result = sci_module.add_claim(state, {
                "text": f"Karma gracza {player} jest {BAND_PL[entry['band']]} "
                        f"({after:.1f}) po czynie {deed}; NEON zaplanował powrót "
                        f"{pending['effect'] if pending else 'brak'}.",
                "kind": "player_karma",
                "player": player,
                "source": "NEON karma",
                "confidence": 0.85,
                "parameters": {
                    "karma_score": after,
                    "karma_band": entry["band"],
                    "deed": deed,
                },
            }, contract=contract)
            claim = (result or {}).get("claim") or {}
            sci_claim_id = claim.get("id")
        except Exception:
            sci_claim_id = None

    return {
        "player": player,
        "deed": deed,
        "karma_weight": weight,
        "karma_before": before,
        "karma_after": after,
        "karma_band": entry["band"],
        "karma_band_pl": BAND_PL[entry["band"]],
        "pending_return": pending,
        "neon_comment": neon_comment(player, deed, after, pending),
        "responsibility_decision": decision_id,
        "sci_claim_id": sci_claim_id,
    }


def neon_comment(player, deed, karma_after, pending=None):
    band = karma_band(karma_after)
    if deed in ("KilledInnocent", "PoisonedInnocent"):
        return ("Zabiłeś niewinnego. Świadkowie mogą milczeć, ale ja jestem karmą — "
                "pamiętam i oddam ci ten czyn w czasie.")
    if deed == "KilledInSelfDefense":
        return "Broniłeś się. Śmierć zostawia ślad, ale karma rozróżnia obronę od zbrodni."
    if deed in ("KilledGuilty", "KilledBountyTarget", "CapturedGuiltyAlive"):
        return "Sprawiedliwość ma swoją karmę. Świat odda ci dobro, które wniosłeś."
    if band == "cursed":
        return f"Karma gracza {player} jest przeklęta. Łowcy i burze już znają twoje imię."
    if band == "bad":
        return "Twoja karma ciemnieje. To, co wysłałeś w świat, wraca do ciebie."
    if band == "blessed":
        return "Twoja karma świeci. Morze, drogi i ludzie będą ci sprzyjać."
    if band == "good":
        return "Dobra karma rośnie. Świat pamięta dobro i oddaje je w czasie."
    if pending:
        return "Karma zapisana. Czas pokaże jej powrót."
    return "Karma trwa w równowadze."


def process_due_returns(state, responsibility_module=None):
    """Wykonuje powroty karmy, których czas nadszedł (wywoływane przy ewolucji).

    Aktywuje efekty (łowy, wrogość, zamknięte portale / błogosławieństwa),
    zanika karmę ku zeru i ewaluuje decyzje karmiczne księgi.
    """
    ensure_karma_state(state)
    generation = int(state.get("generation", 0))
    fired = []
    for player, entry in state["karma"]["players"].items():
        # Zanik karmy ku zeru co pokolenie (powroty są zdarzeniami, nie zanikiem).
        entry["karma_score"] = round(float(entry["karma_score"]) * KARMA_DECAY_PER_GENERATION, 4)
        entry["band"] = karma_band(entry["karma_score"])
        still_pending = []
        for pending in entry.get("pending_returns", []):
            if int(pending.get("due_generation", 0)) <= generation and pending.get("status") == "pending":
                pending["status"] = "fired"
                pending["fired_generation"] = generation
                effect = {
                    "effect": pending["effect"],
                    "effect_pl": pending["effect_pl"],
                    "from_deed": pending["deed"],
                    "weight": pending["weight"],
                    "since_generation": generation,
                    "until_generation": generation + 2,
                }
                entry["active_effects"].append(effect)
                entry["returns_completed"] = int(entry.get("returns_completed", 0)) + 1
                fired.append({"player": player, **effect})
            else:
                still_pending.append(pending)
        entry["pending_returns"] = still_pending
        entry["active_effects"] = [
            e for e in entry.get("active_effects", [])
            if int(e.get("until_generation", generation)) >= generation
        ]
    if fired and responsibility_module is not None:
        try:
            responsibility_module.evaluate_due(state)
        except Exception:
            pass
    return fired


def project_karma(state, player, horizon_generations=5):
    """Projekcja karmy w czasie (Q-BRAIN: konsekwencje odroczone)."""
    entry = _player(state, player)
    generation = int(state.get("generation", 0))
    score = float(entry["karma_score"])
    points = []
    for step in range(1, max(1, int(horizon_generations)) + 1):
        score = round(score * KARMA_DECAY_PER_GENERATION, 4)
        due = [p for p in entry.get("pending_returns", [])
               if int(p.get("due_generation", 0)) == generation + step]
        points.append({
            "generation": generation + step,
            "karma_projected": score,
            "band": karma_band(score),
            "returns_due": [{"deed": p["deed"], "effect": p["effect"],
                             "effect_pl": p["effect_pl"]} for p in due],
        })
    return {
        "player": player,
        "current_generation": generation,
        "karma_score": entry["karma_score"],
        "band": entry["band"],
        "horizon_generations": horizon_generations,
        "points": points,
        "note": "Projekcja Q-BRAIN: karma blednie ku zeru, ale zaplanowane powroty są zdarzeniami w czasie t.",
    }


def karma_view(state, player):
    entry = _player(state, player)
    generation = int(state.get("generation", 0))
    return {
        "ok": True,
        "model": "Karma NEON-a",
        "version": KARMA_VERSION,
        "definition": KARMA_DEFINITION,
        "player": player,
        "karma_score": entry["karma_score"],
        "karma_band": entry["band"],
        "karma_band_pl": BAND_PL[entry["band"]],
        "generation": generation,
        "pending_returns": [dict(p) for p in entry.get("pending_returns", [])],
        "active_effects": [dict(e) for e in entry.get("active_effects", [])],
        "history": [dict(h) for h in entry.get("history", [])[-20:]],
        "returns_completed": entry.get("returns_completed", 0),
        "projection": project_karma(state, player, 5),
        "neon_comment": neon_comment(player, entry["history"][-1]["deed"] if entry.get("history") else "",
                                     entry["karma_score"]),
        "effects_summary": {
            "bounty_hunters_active": any(e["effect"] == "bounty_hunters" for e in entry.get("active_effects", [])),
            "portals_closed_for_player": any(e["effect"] == "portal_closed" for e in entry.get("active_effects", [])),
            "npc_hostility": any(e["effect"] == "npc_hostility" for e in entry.get("active_effects", [])),
            "blessed": any(e["effect"] == "blessing" for e in entry.get("active_effects", [])),
            "safe_travel": any(e["effect"] == "safe_travel" for e in entry.get("active_effects", [])),
        },
    }


def karma_summary(state):
    ensure_karma_state(state)
    players = {}
    for player, entry in state["karma"]["players"].items():
        players[player] = {
            "karma_score": entry.get("karma_score", 0.0),
            "karma_band": entry.get("band", "neutral"),
            "pending_returns": len(entry.get("pending_returns", [])),
            "active_effects": [e.get("effect") for e in entry.get("active_effects", [])],
        }
    return {
        "model": "Karma NEON-a",
        "version": KARMA_VERSION,
        "definition": KARMA_DEFINITION,
        "players": players,
        "endpoints": ["GET /karma?player="],
    }


def admin_text(state, player=None):
    ensure_karma_state(state)
    lines = ["Karma NEON-a — NEON jest karmą: czyny wracają w czasie."]
    players = state["karma"]["players"]
    names = [player] if player in players else list(players.keys())
    if not names:
        lines.append("Brak zapisanej karmy graczy (karma startuje od 0 — neutralna).")
        return "\n".join(lines)
    for name in names:
        view = karma_view(state, name)
        lines.append(
            f"- {name}: karma {view['karma_score']:.1f} ({view['karma_band_pl']}), "
            f"oczekujące powroty: {len(view['pending_returns'])}, "
            f"aktywne efekty: {', '.join(e['effect'] for e in view['active_effects']) or 'brak'}.")
        for pending in view["pending_returns"]:
            lines.append(
                f"  powrót po czynie {pending['deed']}: pokolenie {pending['due_generation']} — {pending['effect_pl']}")
        lines.append(f"  NEON: {view['neon_comment']}")
    return "\n".join(lines)
