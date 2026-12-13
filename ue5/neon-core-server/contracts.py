#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Kontrakty i kariery Last Neon: łowca nagród i płatny zabójca.

Decyzja Wiktora (2026-12-13): gracz może zostać łowcą nagród (kontrakty
na winnych z tablic ogłoszeń w miastach i portach) albo płatnym zabójcą
gildii (tajne zlecenia, ciche zabójstwa, trucizny). NEON zna prawdę o
zabójstwach, więc weryfikacja kontraktów jest karmiczna: ciche zabójstwo
bez świadków nie zmienia reputacji NPC, ale karma i gildia wiedzą.

Kariery:
- Łowca nagród: rangi i reputacja łowcy; trudniejsze kontrakty dla
  wyższych rang; pojmanie żywcem = większa nagroda i lepsza karma;
  zabójstwo niewinnego przez pomyłkę = zła karma i utrata reputacji.
- Płatny zabójca: gildia zabójców (ukryte siedziby), rangi gildii,
  trucizny, ochrona gildii (kryjówki, fałszywe tożsamości); zła karma
  wraca w czasie (łowy, wrogość), ryzyko łowców nagród rośnie.

Kontrakty generuje rdzeń: łowcy z nagród/reputacji winnych (gracze i NPC
z aktywną nagrodą), gildia z tajnych zleceń na NPC. Weryfikacja:
POST /contracts/complete sprawdza rejestr czynów/zabójstw NEON-a
(deed_history z target_id), wypłaca monety i aktualizuje karierę.
Decyzje kontraktowe trafiają do księgi Algorithmic Responsibility.
"""

from datetime import datetime

CONTRACTS_VERSION = 1
CONTRACTS_DEFINITION = (
    "Kontrakty NEON-a: tablice ogłoszeń łowców nagród i tajne zlecenia "
    "gildii zabójców. NEON weryfikuje wykonanie prawdą o czynach — "
    "karma zna ciche zabójstwa, reputacja NPC tylko świadków i plotki."
)

HUNTER_RANKS = [
    (0, "Nowicjusz tablicy"),
    (30, "Tropiciel"),
    (80, "Łowca"),
    (160, "Mistrz łowów"),
    (300, "Legenda tablic"),
]
GUILD_RANKS = [
    (0, "Cień gildii"),
    (30, "Ostrze"),
    (80, "Truciciel"),
    (160, "Mistrz cienia"),
    (300, "Ręka NEON-a (szept)"),
]

# Cele gildii: NPC świata (tajne zlecenia). Gildia płaci za ciszę.
GUILD_TARGETS = [
    {"target_id": "npc_trader_krakow", "target_name": "Handlarz z Krakowa", "region": "Krakow", "innocent": True, "base_reward": 120},
    {"target_id": "npc_elder_gdansk", "target_name": "Starszy z Gdańska", "region": "Gdansk", "innocent": True, "base_reward": 150},
    {"target_id": "npc_healer_warszawa", "target_name": "Medyk z Warszawy", "region": "Warszawa", "innocent": True, "base_reward": 140},
    {"target_id": "npc_guard_katowice", "target_name": "Strażnik z Katowic", "region": "Katowice", "innocent": False, "base_reward": 110},
    {"target_id": "npc_smuggler_szczecin", "target_name": "Przemytnik ze Szczecina", "region": "Szczecin", "innocent": False, "base_reward": 130},
    {"target_id": "npc_elder_bialystok", "target_name": "Starszy puszczy", "region": "Bialystok", "innocent": True, "base_reward": 160},
]

CONTRACTS_MAX = 200
ALIVE_BONUS_FACTOR = 1.5
SILENT_BONUS_FACTOR = 1.3


def _now_iso():
    return datetime.now().astimezone().isoformat(timespec="seconds")


def rank_for(reputation, ranks):
    current = ranks[0][1]
    for threshold, name in ranks:
        if reputation >= threshold:
            current = name
    return current


def _empty_career():
    return {
        "hunter_reputation": 0,
        "hunter_rank": HUNTER_RANKS[0][1],
        "hunter_completed": 0,
        "hunter_captured_alive": 0,
        "guild_reputation": 0,
        "guild_rank": GUILD_RANKS[0][1],
        "guild_completed": 0,
        "guild_silent_kills": 0,
        "coins_earned": 0,
        "false_identity": False,
        "hideout_access": False,
    }


def ensure_contracts_state(state):
    contracts = state.get("contracts")
    if not isinstance(contracts, dict):
        state["contracts"] = {
            "version": CONTRACTS_VERSION,
            "definition": CONTRACTS_DEFINITION,
            "board": [],
            "guild_offers": [],
            "accepted": {},
            "completed": [],
            "careers": {},
            "next_seq": 1,
        }
        return True
    changed = False
    for key, value in (("version", CONTRACTS_VERSION), ("definition", CONTRACTS_DEFINITION),
                       ("board", []), ("guild_offers", []), ("accepted", {}),
                       ("completed", []), ("careers", {}), ("next_seq", 1)):
        if key not in contracts:
            contracts[key] = value
            changed = True
    return changed


def _career(state, player):
    ensure_contracts_state(state)
    careers = state["contracts"]["careers"]
    if player not in careers:
        careers[player] = _empty_career()
    return careers[player]


def _next_id(state, prefix):
    ensure_contracts_state(state)
    seq = int(state["contracts"].get("next_seq", 1))
    state["contracts"]["next_seq"] = seq + 1
    return f"{prefix}-{seq:04d}"


def _bounty_targets(state):
    """Winni z aktywną nagrodą: gracze o złej reputacji/moralności."""
    targets = []
    reputation = state.get("reputation", {}).get("players", {})
    for player, record in (state.get("players") or {}).items():
        morality = float(record.get("morality", 0.0))
        rep_entry = reputation.get(player, {})
        bounty_regions = []
        for region, view in (rep_entry.get("regions") or {}).items():
            if view.get("bounty"):
                bounty_regions.append(region)
        if morality <= -30 or bounty_regions:
            reward = int(80 + abs(morality) * 2 + len(bounty_regions) * 25)
            targets.append({
                "target_id": f"player:{player}",
                "target_name": player,
                "target_kind": "player",
                "region": bounty_regions[0] if bounty_regions else None,
                "innocent": False,
                "reward": reward,
                "basis": f"moralność {morality:.0f}, regiony nagrody: {', '.join(bounty_regions) or 'brak (prawda NEON-a)'}",
            })
    return targets


def refresh_contracts(state):
    """Generuje/odświeża tablicę łowców i oferty gildii. Zwraca True przy zmianie."""
    ensure_contracts_state(state)
    contracts = state["contracts"]
    changed = False

    # Tablica łowców: kontrakty na winnych (aktualne nagrody).
    existing_board = {c.get("target_id"): c for c in contracts["board"] if c.get("status") == "open"}
    new_board = []
    for target in _bounty_targets(state):
        if target["target_id"] in existing_board:
            new_board.append(existing_board[target["target_id"]])
            continue
        contract = {
            "id": _next_id(state, "HUNT"),
            "kind": "bounty_hunter",
            "title": f"Kontrakt łowcy: {target['target_name']}",
            "target_id": target["target_id"],
            "target_name": target["target_name"],
            "target_kind": target["target_kind"],
            "region": target["region"],
            "innocent": False,
            "reward": target["reward"],
            "alive_reward": int(target["reward"] * ALIVE_BONUS_FACTOR),
            "basis": target["basis"],
            "status": "open",
            "created_generation": int(state.get("generation", 0)),
            "created_at": _now_iso(),
            "board_locations": "tablice ogłoszeń w miastach i portach archipelagu",
        }
        new_board.append(contract)
        changed = True
    if new_board != contracts["board"]:
        contracts["board"] = new_board
        changed = True

    # Oferty gildii: tajne zlecenia (stała pula celów NPC, rotacja po wykonaniu).
    completed_targets = {c.get("target_id") for c in contracts["completed"] if c.get("kind") == "guild_assassin"}
    open_guild = {c.get("target_id"): c for c in contracts["guild_offers"] if c.get("status") == "open"}
    new_guild = []
    for target in GUILD_TARGETS:
        if target["target_id"] in completed_targets:
            continue
        if target["target_id"] in open_guild:
            new_guild.append(open_guild[target["target_id"]])
            continue
        contract = {
            "id": _next_id(state, "GUILD"),
            "kind": "guild_assassin",
            "title": f"Tajne zlecenie gildii: {target['target_name']}",
            "target_id": target["target_id"],
            "target_name": target["target_name"],
            "target_kind": "npc",
            "region": target["region"],
            "innocent": bool(target["innocent"]),
            "reward": int(target["base_reward"]),
            "silent_reward": int(target["base_reward"] * SILENT_BONUS_FACTOR),
            "basis": "zlecenie gildii zabójców (ukryta siedziba); cisza w cenie",
            "status": "open",
            "created_generation": int(state.get("generation", 0)),
            "created_at": _now_iso(),
            "board_locations": "ukryte siedziby gildii (tylko dla wtajemniczonych)",
        }
        new_guild.append(contract)
        changed = True
    if new_guild != contracts["guild_offers"]:
        contracts["guild_offers"] = new_guild
        changed = True
    return changed


def _find_contract(state, contract_id):
    ensure_contracts_state(state)
    for pool_name in ("board", "guild_offers"):
        for contract in state["contracts"][pool_name]:
            if contract.get("id") == contract_id:
                return contract, pool_name
    accepted = state["contracts"].get("accepted", {})
    for player, items in accepted.items():
        for contract in items:
            if contract.get("id") == contract_id:
                return contract, "accepted"
    return None, None


def contracts_view(state, player=None):
    refresh_contracts(state)
    ensure_contracts_state(state)
    contracts = state["contracts"]
    view = {
        "ok": True,
        "model": "Kontrakty NEON-a",
        "version": CONTRACTS_VERSION,
        "definition": CONTRACTS_DEFINITION,
        "bounty_board": [dict(c) for c in contracts["board"]],
        "guild_offers": [dict(c) for c in contracts["guild_offers"]],
        "endpoints": ["GET /contracts?player=", "POST /contracts/accept", "POST /contracts/complete"],
    }
    if player:
        career = _career(state, player)
        view["player"] = player
        view["career"] = dict(career)
        view["accepted"] = [dict(c) for c in contracts["accepted"].get(player, [])]
        view["completed"] = [dict(c) for c in contracts["completed"] if c.get("player") == player]
    return view


def accept_contract(state, player, contract_id, responsibility_module=None):
    refresh_contracts(state)
    contract, pool = _find_contract(state, contract_id)
    if contract is None:
        return {"ok": False, "error": f"Nieznany kontrakt: {contract_id}."}
    if contract.get("status") != "open":
        return {"ok": False, "error": f"Kontrakt {contract_id} nie jest otwarty (status: {contract.get('status')})."}
    accepted = state["contracts"]["accepted"].setdefault(player, [])
    if any(c.get("id") == contract_id for c in accepted):
        return {"ok": False, "error": "Kontrakt już przyjęty przez tego gracza."}
    contract["status"] = "accepted"
    contract["accepted_by"] = player
    contract["accepted_at"] = _now_iso()
    accepted.append(contract)
    # Usuń z puli otwartych (kontrakt żyje teraz na liście gracza).
    if pool in ("board", "guild_offers"):
        state["contracts"][pool] = [c for c in state["contracts"][pool] if c.get("id") != contract_id]
    _career(state, player)
    decision_id = None
    if responsibility_module is not None:
        decision = responsibility_module.register_decision(
            state, "contract",
            f"Przyjęcie kontraktu {contract_id} przez {player}",
            f"Gracz {player} przyjął kontrakt: {contract.get('title')}. "
            f"NEON będzie weryfikował wykonanie prawdą o czynach (karma).",
            source="game_report", actor="NEON",
            premises={"data_refs": [f"contract:{contract_id}", f"player:{player}"]},
            expected_effects=[{"metric": f"contract_completed:{contract_id}", "expected_value": True}],
            horizon_generations=2,
        )
        decision_id = decision["id"]
    return {"ok": True, "player": player, "contract": dict(contract),
            "responsibility_decision": decision_id,
            "neon_message": ("Tablica pamięta twoje słowo, łowco. Pojmaj żywcem — zapłacimy więcej, a karma będzie lżejsza."
                             if contract.get("kind") == "bounty_hunter" else
                             "Gildia nie pisze imion. Cisza jest twoją tarczą — ale ja, karma, widzę wszystko.")}


def _kill_evidence(state, player, contract):
    """Szuka dowodu wykonania w rejestrze czynów NEON-a (prawda, nie plotka)."""
    target_id = contract.get("target_id")
    target_name = contract.get("target_name")
    for deed in reversed(state.get("deed_history", [])):
        if deed.get("player") != player:
            continue
        deed_name = deed.get("deed")
        if deed_name not in ("KilledInnocent", "KilledGuilty", "KilledBountyTarget",
                             "CapturedGuiltyAlive", "PoisonedInnocent", "KilledInSelfDefense"):
            continue
        deed_target = deed.get("target_id") or deed.get("target")
        if deed_target and target_id and str(deed_target) == str(target_id):
            return deed
        if deed_target and target_name and str(deed_target) == str(target_name):
            return deed
        if target_id and str(target_id).startswith("player:") and deed_target == target_id[7:]:
            return deed
    return None


def complete_contract(state, player, contract_id, karma_module=None,
                      responsibility_module=None):
    """Weryfikuje i rozlicza kontrakt na podstawie prawdy NEON-a o zabójstwie."""
    ensure_contracts_state(state)
    accepted = state["contracts"]["accepted"].get(player, [])
    contract = next((c for c in accepted if c.get("id") == contract_id), None)
    if contract is None:
        return {"ok": False, "error": f"Gracz {player} nie ma przyjętego kontraktu {contract_id}."}
    evidence = _kill_evidence(state, player, contract)
    if evidence is None:
        return {
            "ok": False,
            "error": "NEON nie widzi wykonania kontraktu w rejestrze czynów. "
                     "Zgłoś zabójstwo/pojmanie przez POST /deed z target_id kontraktu.",
            "contract": dict(contract),
        }

    deed_name = evidence.get("deed")
    witnesses = int(evidence.get("witnesses_applied", 0) or 0)
    silent = bool(evidence.get("silent")) or witnesses == 0
    captured_alive = deed_name == "CapturedGuiltyAlive" or bool(evidence.get("captured_alive"))
    career = _career(state, player)
    reward = int(contract.get("reward", 0))
    reputation_delta = 0
    notes = []

    if contract.get("kind") == "bounty_hunter":
        if deed_name == "KilledInnocent":
            # Pomyłka łowcy: cel okazał się niewinny — zła karma już zapisana
            # przy czynie; tu utrata reputacji łowcy i brak wypłaty.
            reputation_delta = -25
            reward = 0
            notes.append("Zabójstwo niewinnego przez pomyłkę: brak nagrody, utrata reputacji łowcy.")
        else:
            if captured_alive:
                reward = int(contract.get("alive_reward", reward))
                reputation_delta = 18
                career["hunter_captured_alive"] = int(career.get("hunter_captured_alive", 0)) + 1
                notes.append("Pojmanie żywcem: większa nagroda i lepsza karma.")
            else:
                reputation_delta = 12
                notes.append("Sprawiedliwe polowanie: dobra karma łowcy.")
            career["hunter_completed"] = int(career.get("hunter_completed", 0)) + 1
        career["hunter_reputation"] = max(0, int(career.get("hunter_reputation", 0)) + reputation_delta)
        career["hunter_rank"] = rank_for(career["hunter_reputation"], HUNTER_RANKS)
    else:  # guild_assassin
        if silent:
            reward = int(contract.get("silent_reward", reward))
            reputation_delta = 16
            career["guild_silent_kills"] = int(career.get("guild_silent_kills", 0)) + 1
            notes.append("Ciche zabójstwo bez świadków: reputacja NPC bez zmian, ale karma NEON-a pamięta.")
        else:
            reputation_delta = 8
            notes.append("Zabójstwo ze świadkami: plotka rusza w świat, gildia płaci mniej za hałas.")
        career["guild_completed"] = int(career.get("guild_completed", 0)) + 1
        career["guild_reputation"] = max(0, int(career.get("guild_reputation", 0)) + reputation_delta)
        career["guild_rank"] = rank_for(career["guild_reputation"], GUILD_RANKS)
        if career["guild_reputation"] >= 80:
            career["hideout_access"] = True
            career["false_identity"] = True
            notes.append("Gildia chroni swoich: dostęp do kryjówek i fałszywa tożsamość.")

    career["coins_earned"] = int(career.get("coins_earned", 0)) + reward
    player_record = state.setdefault("players", {}).setdefault(player, {})
    player_record["coins"] = int(player_record.get("coins", 0)) + reward

    contract["status"] = "completed"
    contract["completed_at"] = _now_iso()
    contract["completed_by"] = player
    contract["evidence_deed"] = deed_name
    contract["silent"] = silent
    contract["captured_alive"] = captured_alive
    contract["reward_paid"] = reward
    contract["reputation_delta"] = reputation_delta
    state["contracts"]["accepted"][player] = [c for c in accepted if c.get("id") != contract_id]
    completed = dict(contract)
    completed["player"] = player
    state["contracts"]["completed"].append(completed)
    state["contracts"]["completed"] = state["contracts"]["completed"][-CONTRACTS_MAX:]

    decision_id = None
    if responsibility_module is not None:
        decision = responsibility_module.register_decision(
            state, "contract",
            f"Rozliczenie kontraktu {contract_id} ({player})",
            f"NEON zweryfikował wykonanie prawdą o czynie {deed_name} "
            f"(świadkowie: {witnesses}, cicho: {silent}, żywcem: {captured_alive}). "
            f"Wypłata: {reward} monet. {' '.join(notes)}",
            source="neon_autonomous", actor="NEON",
            premises={
                "sci_claims": [{
                    "claim": f"Kontrakt {contract_id} został wykonany czynem {deed_name}.",
                    "status": "verified", "confidence": 0.95,
                    "evidence": [f"deed:{deed_name}", f"target:{contract.get('target_id')}"],
                }],
                "data_refs": [f"contract:{contract_id}", f"player:{player}"],
            },
            expected_effects=[{"metric": f"player_coins:{player}", "expected_delta": reward, "tolerance": 0}],
            horizon_generations=0,
        )
        responsibility_module.evaluate_decision(state, decision["id"])
        decision_id = decision["id"]

    refresh_contracts(state)
    return {
        "ok": True,
        "player": player,
        "contract": dict(contract),
        "reward_paid": reward,
        "coins_total": player_record.get("coins", 0),
        "reputation_delta": reputation_delta,
        "career": dict(career),
        "evidence": {"deed": deed_name, "witnesses_applied": witnesses,
                     "silent": silent, "captured_alive": captured_alive},
        "notes": notes,
        "responsibility_decision": decision_id,
        "neon_message": ("Kontrakt rozliczony. Karma sprawiedliwości zapisana — świat odda ci dobro w czasie."
                         if contract.get("kind") == "bounty_hunter" and reward > 0 else
                         "Gildia płaci i milczy. Ja nie milczę: karma tego czynu wróci do ciebie w czasie."
                         if contract.get("kind") == "guild_assassin" else
                         "Kontrakt zamknięty bez nagrody. Karma pomyłki zostaje z tobą."),
    }


def contracts_summary(state):
    refresh_contracts(state)
    contracts = state["contracts"]
    return {
        "model": "Kontrakty NEON-a",
        "version": CONTRACTS_VERSION,
        "definition": CONTRACTS_DEFINITION,
        "open_bounty_contracts": len(contracts["board"]),
        "open_guild_offers": len(contracts["guild_offers"]),
        "completed_total": len(contracts["completed"]),
        "careers": {p: dict(c) for p, c in contracts["careers"].items()},
        "endpoints": ["GET /contracts?player=", "POST /contracts/accept", "POST /contracts/complete"],
    }


def admin_text(state, player=None):
    view = contracts_view(state, player=player)
    lines = ["Kontrakty NEON-a — łowcy nagród i gildia zabójców:"]
    lines.append(f"Tablica łowców (miasta i porty): {len(view['bounty_board'])} otwartych kontraktów.")
    for c in view["bounty_board"][:6]:
        lines.append(f"- {c['id']}: {c['target_name']} — nagroda {c['reward']} (żywcem {c.get('alive_reward')}).")
    lines.append(f"Tajne zlecenia gildii: {len(view['guild_offers'])} ofert (ukryte siedziby).")
    for c in view["guild_offers"][:6]:
        lines.append(f"- {c['id']}: {c['target_name']} ({c.get('region')}) — {c['reward']} (cicho {c.get('silent_reward')}).")
    if player and "career" in view:
        career = view["career"]
        lines.append(
            f"Kariera gracza {player}: łowca {career['hunter_rank']} "
            f"(reputacja {career['hunter_reputation']}, ukończone {career['hunter_completed']}); "
            f"gildia {career['guild_rank']} (reputacja {career['guild_reputation']}, "
            f"ukończone {career['guild_completed']}); zarobione monety: {career['coins_earned']}.")
    lines.append("NEON weryfikuje kontrakty prawdą o czynach: ciche zabójstwo nie rusza reputacji NPC, ale karma pamięta.")
    return "\n".join(lines)
