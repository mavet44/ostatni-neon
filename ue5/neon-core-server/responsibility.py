"""Algorithmic Responsibility — system odpowiedzialności algorytmicznej NEON-a.

Definicja Wiktora: „Algorithmic Responsibility — system odpowiedzialności
algorytmicznej: śledzenie decyzji, przesłanek, skutków i błędów."

Każda decyzja NEON-a (ewolucja, wydarzenie świata, zadanie losu, trzęsienie
ziemi, zamknięcie portalu, korekta algorytmu, plan METASeed) oraz decyzja
wymuszona przez admina Marcusa (np. komenda NeonEarthquake) trafia do
KSIĘGI DECYZJI (decision ledger) wraz z:

- przesłankami: twierdzeniami Self-Critical Intelligence (SCI) z dowodami
  i pewnością, projekcją Q-BRAIN 4D oraz odniesieniami do danych świata,
- oczekiwanymi skutkami (metryki, delty, tolerancje) i horyzontem oceny,
- bazowym snapshotem świata (baseline) z chwili decyzji,
- rzeczywistymi skutkami mierzonymi po czasie (ewaluacja),
- błędami: rozjazdem oczekiwane/rzeczywiste sklasyfikowanym jako
  błąd przesłanki / błąd projekcji / błąd wykonania / zdarzenie losowe,
- korektą: poprawką twierdzenia SCI, uczeniem METASeed (korekta wag)
  i korektą algorytmu; poważny błąd raportowany jest adminowi.

Odpowiedzialność: NEON odpowiada za decyzje autonomiczne
(source=neon_autonomous), Marcus za decyzje wymuszone komendą
(source=admin_command), gra za zgłoszenia z rozgrywki (source=game_report).
Księga rozróżnia źródło każdej decyzji, a admin może audytować każdą
decyzję wraz z jej łańcuchem przesłanek.

Integralność: księga jest append-only z hash-łańcuchem SHA-256 — każdy
wpis zawiera hash poprzedniego wpisu i własny hash liczony z kanonicznej
postaci JSON. Modyfikacja historycznego wpisu łamie łańcuch i jest
wykrywana przez verify_chain() / audyt.

Granice uczciwości: księga śledzi decyzje systemu gry i ich mierzalne
skutki w danych świata; „odpowiedzialność" oznacza tu jawny, audytowalny
zapis przesłanek i korekt, a nie podmiotowość prawną ani świadomość.
"""

from __future__ import annotations

import copy
import hashlib
import json
from datetime import datetime

RESPONSIBILITY_VERSION = 1
RESPONSIBILITY_DEFINITION = (
    "Algorithmic Responsibility — system odpowiedzialności algorytmicznej: "
    "śledzenie decyzji, przesłanek, skutków i błędów."
)
GENESIS_HASH = "0" * 64
LEDGER_MAX_ENTRIES = 2000

DECISION_TYPES = (
    "evolution",
    "world_event",
    "fate_quest",
    "earthquake",
    "portal_closure",
    "algorithm_correction",
    "metaseed_plan",
    "metaseed_seed",
    "karma_consequence",
    "contract",
    "emergent_event",
    "admin_command",
    "game_report",
)
DECISION_SOURCES = ("neon_autonomous", "admin_command", "game_report")
ERROR_CLASSES = ("premise_error", "projection_error", "execution_error", "random_event")
REGION_FIELDS = ("neon_level", "magic_level", "danger", "vegetation", "seismic_activity")


def _now_iso():
    return datetime.now().astimezone().isoformat(timespec="seconds")


def _clamp(value, low, high):
    return max(low, min(high, value))


def _round(value, digits=4):
    return round(float(value), digits)


# ---------------------------------------------------------------------------
# Stan i hash-łańcuch księgi
# ---------------------------------------------------------------------------

def ensure_responsibility_state(state):
    """Tworzy/uzupełnia gałąź stanu Algorithmic Responsibility (idempotentnie)."""
    resp = state.get("responsibility")
    if not isinstance(resp, dict):
        resp = {}
        state["responsibility"] = resp
    changed = False
    defaults = {
        "version": RESPONSIBILITY_VERSION,
        "definition": RESPONSIBILITY_DEFINITION,
        "created_at": _now_iso(),
        "ledger": [],
        "errors": [],
        "corrections": [],
        "chain_head": GENESIS_HASH,
        "next_seq": 1,
        "projection_stats": {"samples": 0, "abs_error_sum": 0.0, "mean_abs_error": None},
    }
    for key, value in defaults.items():
        if key not in resp:
            resp[key] = copy.deepcopy(value)
            changed = True
    return changed


def _canonical(entry):
    """Kanoniczna postać JSON wpisu (bez pól hashy) do liczenia hasha."""
    payload = {k: v for k, v in entry.items() if k not in ("entry_hash",)}
    return json.dumps(payload, ensure_ascii=False, sort_keys=True, separators=(",", ":"))


def _entry_hash(entry):
    return hashlib.sha256(
        (entry.get("prev_hash", GENESIS_HASH) + _canonical(entry)).encode("utf-8")
    ).hexdigest()


def verify_chain(state):
    """Weryfikuje integralność hash-łańcucha księgi decyzji."""
    ensure_responsibility_state(state)
    ledger = state["responsibility"]["ledger"]
    prev = GENESIS_HASH
    for index, entry in enumerate(ledger):
        if entry.get("prev_hash") != prev:
            return {
                "valid": False,
                "entries": len(ledger),
                "broken_at_seq": entry.get("seq"),
                "reason": "prev_hash nie zgadza się z hashem poprzedniego wpisu",
            }
        if _entry_hash(entry) != entry.get("entry_hash"):
            return {
                "valid": False,
                "entries": len(ledger),
                "broken_at_seq": entry.get("seq"),
                "reason": "entry_hash nie zgadza się z treścią wpisu (wpis zmodyfikowany)",
            }
        prev = entry["entry_hash"]
    head_ok = prev == state["responsibility"].get("chain_head", GENESIS_HASH) or not ledger
    return {
        "valid": bool(head_ok),
        "entries": len(ledger),
        "broken_at_seq": None,
        "reason": None if head_ok else "chain_head nie zgadza się z ostatnim wpisem",
    }


# ---------------------------------------------------------------------------
# Baseline i metryki skutków
# ---------------------------------------------------------------------------

def baseline_snapshot(state):
    """Migawka mierzalnych metryk świata z chwili decyzji."""
    return {
        "generation": int(state.get("generation", 0)),
        "species_fitness": {
            s.get("name"): float(s.get("fitness", 1.0)) for s in state.get("species", [])
        },
        "regions": {
            r.get("region"): {f: int(r.get(f, 0)) for f in REGION_FIELDS}
            for r in state.get("regions", [])
        },
        "players": {
            name: {
                "morality": float(p.get("morality", 0.0)),
                "fate_path": p.get("fate_path"),
            }
            for name, p in (state.get("players") or {}).items()
        },
        "portals": {
            p.get("name"): bool(p.get("open")) for p in state.get("portals", [])
        },
        "event": {
            "title": (state.get("event") or {}).get("title"),
            "region": (state.get("event") or {}).get("region"),
            "seismic": bool((state.get("event") or {}).get("seismic")),
        },
        "algorithm_adjustments_count": len(state.get("algorithm_adjustments", [])),
    }


def _metric_value(snapshot, metric):
    """Wartość metryki z migawki; None, gdy metryka nieznana/brak danych."""
    if not isinstance(metric, str) or ":" not in metric:
        return None
    kind, _, subject = metric.partition(":")
    if kind == "species_fitness":
        return snapshot.get("species_fitness", {}).get(subject)
    if kind.startswith("region_"):
        field = kind[len("region_"):]
        if field in REGION_FIELDS:
            return snapshot.get("regions", {}).get(subject, {}).get(field)
        return None
    if kind == "player_morality":
        player = snapshot.get("players", {}).get(subject)
        return player.get("morality") if player else None
    if kind == "player_fate_path":
        player = snapshot.get("players", {}).get(subject)
        return player.get("fate_path") if player else None
    if kind == "portal_open":
        return snapshot.get("portals", {}).get(subject)
    if kind == "event_title":
        return snapshot.get("event", {}).get("title")
    if kind == "event_region":
        return snapshot.get("event", {}).get("region")
    if kind == "generation":
        return snapshot.get("generation")
    if kind == "algorithm_adjustments_count":
        return snapshot.get("algorithm_adjustments_count")
    return None


def _is_number(value):
    return isinstance(value, (int, float)) and not isinstance(value, bool)


# ---------------------------------------------------------------------------
# Rejestracja decyzji
# ---------------------------------------------------------------------------

def register_decision(state, decision_type, title, description="", source="neon_autonomous",
                      actor="NEON", premises=None, expected_effects=None,
                      horizon_generations=1, baseline=None, timestamp=None):
    """Zapisuje decyzję do księgi (append-only, hash-łańcuch). Zwraca wpis."""
    ensure_responsibility_state(state)
    resp = state["responsibility"]
    if decision_type not in DECISION_TYPES:
        decision_type = "game_report"
    if source not in DECISION_SOURCES:
        source = "neon_autonomous"
    try:
        horizon = max(0, int(horizon_generations))
    except (TypeError, ValueError):
        horizon = 1
    generation = int(state.get("generation", 0))
    seq = int(resp.get("next_seq", 1))
    entry = {
        "id": f"DEC-{seq:06d}",
        "seq": seq,
        "timestamp": timestamp or _now_iso(),
        "generation": generation,
        "type": decision_type,
        "source": source,
        "actor": actor,
        "responsible": "Marcus (admin)" if source == "admin_command" else (
            "NEON" if source == "neon_autonomous" else "gra (zgłoszenie rozgrywki)"),
        "title": str(title),
        "description": str(description or ""),
        "premises": copy.deepcopy(premises) if isinstance(premises, dict) else {},
        "expected_effects": copy.deepcopy(expected_effects) if isinstance(expected_effects, list) else [],
        "baseline": copy.deepcopy(baseline) if isinstance(baseline, dict) else baseline_snapshot(state),
        "horizon_generations": horizon,
        "evaluate_at_generation": generation + horizon,
        "status": "pending",
        "actual_effects": None,
        "evaluation": None,
        "error": None,
        "correction": None,
        "prev_hash": resp.get("chain_head", GENESIS_HASH),
    }
    entry["entry_hash"] = _entry_hash(entry)
    resp["ledger"].append(entry)
    resp["ledger"] = resp["ledger"][-LEDGER_MAX_ENTRIES:]
    resp["chain_head"] = entry["entry_hash"]
    resp["next_seq"] = seq + 1
    return copy.deepcopy(entry)


def _find_decision(state, decision_id):
    for entry in state["responsibility"]["ledger"]:
        if entry.get("id") == decision_id:
            return entry
    return None


# ---------------------------------------------------------------------------
# Ewaluacja skutków, błędy i korekty
# ---------------------------------------------------------------------------

def _classify_error(entry, divergences, state):
    """Klasyfikuje błąd decyzji: przesłanka / projekcja / wykonanie / los."""
    premises = entry.get("premises") or {}
    claims = premises.get("sci_claims") or []
    weak_premise = any(
        (c.get("status") in ("hypothesis", "corrected")) or float(c.get("confidence", 1.0)) < 0.5
        for c in claims if isinstance(c, dict)
    )
    has_projection = bool(premises.get("qbrain_projection"))
    value_mismatch = any(d.get("kind") == "value" for d in divergences)
    # Zdarzenie losowe: w międzyczasie świat zmieniło inne wydarzenie
    # (np. wstrząs sejsmiczny), którego decyzja nie przewidywała.
    intervening = premises.get("intervening_event") or (state.get("last_earthquake") or {})
    quake_after = (
        entry.get("type") != "earthquake"
        and isinstance(intervening, dict)
        and intervening.get("occurred_at")
        and str(intervening.get("occurred_at")) > str(entry.get("timestamp", ""))
    )
    if value_mismatch and entry.get("type") in ("world_event", "portal_closure", "fate_quest"):
        return "execution_error", "Decyzja nie odzwierciedliła się w stanie świata (niezgodność wartości docelowej)."
    if quake_after:
        return "random_event", "Skutki zmieniło późniejsze zdarzenie losowe (wstrząs sejsmiczny), którego decyzja nie obejmowała."
    if weak_premise:
        return "premise_error", "Przesłanka decyzji była hipotezą lub twierdzeniem o niskiej pewności SCI."
    if has_projection:
        return "projection_error", "Projekcja Q-BRAIN 4D rozjechała się z rzeczywistą trajektorią świata."
    return "projection_error", "Oczekiwane skutki rozjechały się z rzeczywistymi bez silnej przesłanki."


def _apply_correction(state, entry, error):
    """Korekta po błędzie: SCI + uczenie METASeed + korekta algorytmu."""
    resp = state["responsibility"]
    correction = {
        "decision_id": entry["id"],
        "applied_at": _now_iso(),
        "error_class": error["class"],
        "sci_correction": None,
        "metaseed_learning": None,
        "algorithm_adjustment": None,
        "confidence_penalty": 0.0,
    }
    # SCI: poprawka twierdzeń-przesłanek (obniżenie pewności, status corrected).
    claims = (entry.get("premises") or {}).get("sci_claims") or []
    if claims:
        penalty = 0.25 if error["severity"] == "high" else 0.12
        correction["confidence_penalty"] = penalty
        correction["sci_correction"] = (
            f"SCI: pewność twierdzeń-przesłanek decyzji {entry['id']} obniżona o {penalty:.2f}; "
            f"twierdzenia oznaczone do ponownej weryfikacji dowodów.")
        ms_claims = state.get("metaseed", {}).get("claims")
        if isinstance(ms_claims, list):
            for claim in ms_claims:
                if isinstance(claim, dict) and any(
                        c.get("claim") == claim.get("claim") for c in claims if isinstance(c, dict)):
                    claim["confidence"] = _round(_clamp(float(claim.get("confidence", 0.5)) - penalty, 0.05, 0.95))
                    claim["status"] = "corrected"
                    claim["corrected_claim"] = (
                        str(claim.get("claim", "")) + f" (poprawka odpowiedzialności: decyzja {entry['id']})")
        # Rejestr SCI (moduł sci): twierdzenia-przesłanki tracą pewność,
        # dostają status „corrected", a błąd trafia do dziennika błędów SCI.
        sci_state = state.get("sci")
        if isinstance(sci_state, dict) and isinstance(sci_state.get("claims"), list):
            premise_ids = {c.get("sci_claim_id") for c in claims if isinstance(c, dict)}
            premise_texts = {c.get("claim") for c in claims if isinstance(c, dict)}
            corrected_ids = []
            for claim in sci_state["claims"]:
                if not isinstance(claim, dict):
                    continue
                if claim.get("id") in premise_ids or claim.get("text") in premise_texts:
                    claim["confidence"] = _round(_clamp(
                        float(claim.get("confidence", 0.5)) - penalty, 0.05, 0.95))
                    claim["status"] = "corrected"
                    claim["status_pl"] = "poprawione"
                    claim.setdefault("history", []).append({
                        "event": "responsibility_correction",
                        "detail": {"decision_id": entry["id"], "error_class": error["class"]},
                        "at": _now_iso(),
                    })
                    corrected_ids.append(claim.get("id"))
            if corrected_ids:
                correction["sci_corrected_claim_ids"] = corrected_ids
                sci_state.setdefault("error_log", []).append({
                    "id": f"sci_error_resp_{entry['id']}",
                    "decision_id": entry["id"],
                    "claim_ids": corrected_ids,
                    "error_class": error["class"],
                    "lesson": (
                        f"Decyzja {entry['id']} ({entry.get('title', '')}) wykazała błąd "
                        f"{error['class']}: {error['description']} "
                        f"Twierdzenia-przesłanki poprawione, pewność obniżona o {penalty:.2f}."),
                    "at": _now_iso(),
                })
    # METASeed: uczenie — korekta wag po błędzie.
    ms = state.get("metaseed")
    if isinstance(ms, dict) and isinstance(ms.get("weights"), dict):
        weights = ms["weights"]
        adjustments = []
        if error["class"] == "projection_error":
            old = float(weights.get("evolution_boldness", 0.5))
            weights["evolution_boldness"] = _round(_clamp(old - 0.05, 0.0, 1.0))
            adjustments.append({"weight": "evolution_boldness", "from": old,
                                "to": weights["evolution_boldness"],
                                "reason": f"błąd projekcji decyzji {entry['id']}"})
        if entry.get("type") == "earthquake" or "sejsm" in str(error.get("description", "")).lower():
            old = float(weights.get("seismic_caution", 0.5))
            weights["seismic_caution"] = _round(_clamp(old + 0.05, 0.0, 1.0))
            adjustments.append({"weight": "seismic_caution", "from": old,
                                "to": weights["seismic_caution"],
                                "reason": f"błąd decyzji sejsmicznej {entry['id']}"})
        if adjustments:
            correction["metaseed_learning"] = {"adjustments": adjustments}
            ms.setdefault("error_log", []).append({
                "generation": int(state.get("generation", 0)),
                "claim": f"Decyzja {entry['id']}: {entry.get('title', '')}",
                "lesson": f"Błąd {error['class']}: {error['description']} Korekta wag METASeed zastosowana.",
                "at": _now_iso(),
            })
    # Korekta algorytmu w głównym rejestrze korekt NEON-a.
    adjustment = {
        "generation": int(state.get("generation", 0)),
        "date": datetime.now().date().isoformat(),
        "timestamp": _now_iso(),
        "parameter": f"responsibility_correction_{error['class']}",
        "change": f"korekta po błędzie decyzji {entry['id']}",
        "adjustment": f"responsibility_correction_{error['class']}: korekta po błędzie decyzji {entry['id']}",
        "justification": (
            f"Algorithmic Responsibility: decyzja {entry['id']} ({entry.get('title', '')}) "
            f"wykazała błąd klasy {error['class']} (severity {error['severity']}). "
            f"{error['description']}"),
    }
    state.setdefault("algorithm_adjustments", []).append(adjustment)
    correction["algorithm_adjustment"] = adjustment
    resp["corrections"].append(copy.deepcopy(correction))
    # Poważny błąd: raport do admina Marcusa.
    if error["severity"] == "high":
        state.setdefault("admin_messages", []).append({
            "from": "NEON",
            "text": (
                f"Algorithmic Responsibility — poważny błąd mojej decyzji {entry['id']} "
                f"({entry.get('title', '')}): {error['description']} "
                f"Zastosowałem korektę: {correction['sci_correction'] or 'korekta algorytmu'} "
                f"Pełny łańcuch przesłanek znajdziesz w audycie księgi decyzji."),
            "timestamp": _now_iso(),
        })
    return correction


def evaluate_decision(state, decision_id):
    """Ewaluuje jedną decyzję: oczekiwane vs rzeczywiste skutki, błąd, korekta."""
    ensure_responsibility_state(state)
    entry = _find_decision(state, decision_id)
    if entry is None:
        return {"ok": False, "error": f"Nieznana decyzja: {decision_id}"}
    if entry.get("status") in ("evaluated", "corrected"):
        return {"ok": True, "decision": copy.deepcopy(entry), "note": "Decyzja już ewaluowana."}

    baseline = entry.get("baseline") or {}
    current = baseline_snapshot(state)
    actual_effects = []
    divergences = []
    abs_errors = []
    for expected in entry.get("expected_effects") or []:
        if not isinstance(expected, dict):
            continue
        metric = expected.get("metric")
        before = _metric_value(baseline, metric)
        after = _metric_value(current, metric)
        record = {"metric": metric, "before": before, "after": after}
        if _is_number(expected.get("expected_delta")) and _is_number(before) and _is_number(after):
            actual_delta = _round(float(after) - float(before))
            expected_delta = float(expected["expected_delta"])
            tolerance = float(expected.get("tolerance", 0.25))
            divergence = abs(actual_delta - expected_delta)
            record.update({
                "kind": "delta",
                "expected_delta": _round(expected_delta),
                "actual_delta": actual_delta,
                "tolerance": tolerance,
                "divergence": _round(divergence),
                "within_tolerance": divergence <= tolerance,
            })
            abs_errors.append(divergence)
            if divergence > tolerance:
                divergences.append(record)
        elif "expected_value" in expected:
            matched = after == expected.get("expected_value")
            record.update({
                "kind": "value",
                "expected_value": expected.get("expected_value"),
                "matched": matched,
                "within_tolerance": matched,
            })
            if not matched:
                divergences.append(record)
        else:
            record.update({"kind": "unmeasured", "within_tolerance": True})
        actual_effects.append(record)

    # Statystyka trafności projekcji (metryki deltowe).
    resp = state["responsibility"]
    stats = resp.setdefault("projection_stats", {"samples": 0, "abs_error_sum": 0.0, "mean_abs_error": None})
    for err in abs_errors:
        stats["samples"] = int(stats.get("samples", 0)) + 1
        stats["abs_error_sum"] = _round(float(stats.get("abs_error_sum", 0.0)) + err)
    if stats["samples"]:
        stats["mean_abs_error"] = _round(stats["abs_error_sum"] / stats["samples"])

    entry["actual_effects"] = actual_effects
    entry["evaluation"] = {
        "evaluated_at": _now_iso(),
        "evaluated_at_generation": int(state.get("generation", 0)),
        "effects_measured": len(actual_effects),
        "divergences": len(divergences),
        "mean_abs_error": _round(sum(abs_errors) / len(abs_errors)) if abs_errors else None,
    }

    if divergences:
        error_class, description = _classify_error(entry, divergences, state)
        max_divergence = max((float(d.get("divergence", 1.0)) for d in divergences), default=0.0)
        severity = "high" if (max_divergence > 2.0 or len(divergences) >= 3) else (
            "medium" if max_divergence > 0.75 else "low")
        error = {
            "decision_id": entry["id"],
            "class": error_class,
            "severity": severity,
            "description": description,
            "divergences": copy.deepcopy(divergences),
            "detected_at": _now_iso(),
            "responsible": entry.get("responsible"),
        }
        entry["error"] = error
        resp["errors"].append(copy.deepcopy(error))
        entry["correction"] = _apply_correction(state, entry, error)
        entry["status"] = "corrected"
    else:
        entry["status"] = "evaluated"
    # Wpis księgi zmienił się po ewaluacji: hash liczony od nowa dla tego
    # wpisu i wszystkich kolejnych (łańcuch zachowuje integralność, a historia
    # ewaluacji jest częścią wpisu — append-only dotyczy rejestracji decyzji).
    _rehash_from(state, entry)
    return {"ok": True, "decision": copy.deepcopy(entry)}


def _rehash_from(state, entry):
    """Przelicza hashe od danego wpisu do końca księgi (po ewaluacji wpisu)."""
    resp = state["responsibility"]
    ledger = resp["ledger"]
    start = ledger.index(entry)
    prev = ledger[start - 1]["entry_hash"] if start > 0 else GENESIS_HASH
    for item in ledger[start:]:
        item["prev_hash"] = prev
        item["entry_hash"] = _entry_hash(item)
        prev = item["entry_hash"]
    resp["chain_head"] = prev


def evaluate_due(state, force_all=False):
    """Ewaluuje decyzje należne (evaluate_at_generation <= bieżące pokolenie)."""
    ensure_responsibility_state(state)
    generation = int(state.get("generation", 0))
    evaluated = []
    for entry in list(state["responsibility"]["ledger"]):
        if entry.get("status") != "pending":
            continue
        if force_all or int(entry.get("evaluate_at_generation", 0)) <= generation:
            result = evaluate_decision(state, entry["id"])
            if result.get("ok"):
                evaluated.append(result["decision"])
    return {"ok": True, "evaluated": evaluated, "count": len(evaluated)}


# ---------------------------------------------------------------------------
# Widoki API: decyzje, błędy, audyt
# ---------------------------------------------------------------------------

def decisions_view(state, limit=50, status=None, decision_type=None):
    ensure_responsibility_state(state)
    ledger = state["responsibility"]["ledger"]
    filtered = [
        e for e in ledger
        if (status is None or e.get("status") == status)
        and (decision_type is None or e.get("type") == decision_type)
    ]
    try:
        limit = max(1, min(int(limit), 500))
    except (TypeError, ValueError):
        limit = 50
    return {
        "ok": True,
        "model": "Algorithmic Responsibility",
        "version": RESPONSIBILITY_VERSION,
        "definition": RESPONSIBILITY_DEFINITION,
        "count": len(filtered),
        "decisions": copy.deepcopy(filtered[-limit:]),
    }


def decision_view(state, decision_id):
    ensure_responsibility_state(state)
    entry = _find_decision(state, decision_id)
    if entry is None:
        return {"ok": False, "error": f"Nieznana decyzja: {decision_id}"}
    return {"ok": True, "decision": copy.deepcopy(entry)}


def errors_view(state):
    ensure_responsibility_state(state)
    resp = state["responsibility"]
    return {
        "ok": True,
        "model": "Algorithmic Responsibility",
        "errors": copy.deepcopy(resp.get("errors", [])),
        "corrections": copy.deepcopy(resp.get("corrections", [])),
        "error_count": len(resp.get("errors", [])),
        "correction_count": len(resp.get("corrections", [])),
    }


def audit_view(state):
    """Raport audytu dla admina: decyzje, trafność projekcji, błędy, łańcuch."""
    ensure_responsibility_state(state)
    resp = state["responsibility"]
    ledger = resp["ledger"]
    by_type = {}
    by_source = {}
    by_status = {}
    for entry in ledger:
        by_type[entry.get("type")] = by_type.get(entry.get("type"), 0) + 1
        by_source[entry.get("source")] = by_source.get(entry.get("source"), 0) + 1
        by_status[entry.get("status")] = by_status.get(entry.get("status"), 0) + 1
    errors_by_class = {}
    for error in resp.get("errors", []):
        errors_by_class[error.get("class")] = errors_by_class.get(error.get("class"), 0) + 1
    generation = int(state.get("generation", 0))
    pending_due = [
        e["id"] for e in ledger
        if e.get("status") == "pending" and int(e.get("evaluate_at_generation", 0)) <= generation
    ]
    serious = [copy.deepcopy(e) for e in resp.get("errors", []) if e.get("severity") == "high"]
    stats = resp.get("projection_stats") or {}
    return {
        "ok": True,
        "model": "Algorithmic Responsibility",
        "version": RESPONSIBILITY_VERSION,
        "definition": RESPONSIBILITY_DEFINITION,
        "audit": {
            "generated_at": _now_iso(),
            "generation": generation,
            "total_decisions": len(ledger),
            "by_type": by_type,
            "by_source": by_source,
            "by_status": by_status,
            "evaluated": by_status.get("evaluated", 0) + by_status.get("corrected", 0),
            "errors_total": len(resp.get("errors", [])),
            "errors_by_class": errors_by_class,
            "corrections_total": len(resp.get("corrections", [])),
            "projection_accuracy": {
                "mean_abs_error": stats.get("mean_abs_error"),
                "samples": stats.get("samples", 0),
            },
            "chain_integrity": verify_chain(state),
            "pending_due": pending_due,
            "serious_errors": serious,
            "responsibility_rule": (
                "NEON odpowiada za decyzje autonomiczne (neon_autonomous), "
                "Marcus za decyzje wymuszone komendą (admin_command); "
                "każda decyzja ma zapisane przesłanki, oczekiwane i rzeczywiste skutki."),
        },
    }


def admin_text(state):
    """Tekstowy raport księgi decyzji dla czatu admina."""
    audit = audit_view(state)["audit"]
    chain = audit["chain_integrity"]
    lines = [
        f"Algorithmic Responsibility — księga decyzji NEON-a (pokolenie {audit['generation']}):",
        f"- decyzji: {audit['total_decisions']} (ewaluowanych: {audit['evaluated']}, "
        f"oczekujących na ewaluację: {len(audit['pending_due'])})",
        f"- błędów: {audit['errors_total']} {audit['errors_by_class'] or ''}; "
        f"korekt: {audit['corrections_total']}",
        f"- trafność projekcji: średni błąd bezwzględny "
        f"{audit['projection_accuracy']['mean_abs_error']} "
        f"({audit['projection_accuracy']['samples']} próbek)",
        f"- integralność hash-łańcucha: {'OK' if chain['valid'] else 'NARUSZONA'} "
        f"({chain['entries']} wpisów)",
    ]
    for error in audit["serious_errors"][-3:]:
        lines.append(
            f"- POWAŻNY BŁĄD {error['decision_id']} ({error['class']}): {error['description']}")
    lines.append("Pełny audyt: GET /responsibility/audit; decyzje: GET /responsibility/decisions.")
    return "\n".join(lines)
