#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Self-Critical Intelligence (SCI) — formalny mechanizm poznawczy NEON-a.

Definicja Wiktora:
    „Self-Critical Intelligence — mechanizm generowania twierdzeń,
    krytykowania ich, weryfikacji dowodów i poprawiania błędów. Dla Neona.”

SCI formalizuje wcześniejszy samokrytycyzm ewolucji NEON-a w jawny cykl:
  1. NEON generuje twierdzenie o świecie,
  2. NEON krytykuje własne twierdzenie (kontrprzykłady, alternatywy,
     braki danych, nadmierne uogólnienia),
  3. NEON weryfikuje dowody w danych świata, historii Q-BRAIN 4D,
     projekcjach Q-BRAIN 4D i regułach QPY SPATIAL,
  4. NEON poprawia albo odrzuca twierdzenie, zapisuje błąd i lekcję
     oraz — gdy trzeba — korektę algorytmu.

Decyzje świata mogą opierać się na twierdzeniach zweryfikowanych.
Hipotezy mogą być użyte tylko jawnie jako hipotezy, z oznaczoną
niepewnością; nie wolno ich przedstawiać adminowi jako pewnej wiedzy.
"""

from __future__ import annotations

import copy
import hashlib
import math
import re
import unicodedata
from datetime import datetime

import qbrain4d
import qpy_spatial

SCI_NAME = "Self-Critical Intelligence"
SCI_VERSION = 1
SCI_DEFINITION = (
    "Self-Critical Intelligence — mechanizm generowania twierdzeń, "
    "krytykowania ich, weryfikacji dowodów i poprawiania błędów. Dla Neona."
)

CLAIMS_MAX = 300
ERRORS_MAX = 200
CYCLE_LOG_MAX = 120
EVIDENCE_PER_CLAIM_MAX = 40
CRITIQUES_PER_CLAIM_MAX = 30

STATUS_HYPOTHESIS = "hypothesis"
STATUS_CRITICIZED = "criticized"
STATUS_VERIFIED = "verified"
STATUS_REJECTED = "rejected"
STATUS_CORRECTED = "corrected"
STATUS_PL = {
    STATUS_HYPOTHESIS: "hipoteza",
    STATUS_CRITICIZED: "krytykowane",
    STATUS_VERIFIED: "zweryfikowane",
    STATUS_REJECTED: "odrzucone",
    STATUS_CORRECTED: "poprawione",
}
STATUS_FROM_PL = {value: key for key, value in STATUS_PL.items()}

VERDICT_SUPPORTED = "supported"
VERDICT_PARTIALLY_SUPPORTED = "partially_supported"
VERDICT_REFUTED = "refuted"
VERDICT_INCONCLUSIVE = "inconclusive"

REGION_DISPLAY_PL = {
    "BielskoBiala": "Bielsko-Biała",
    "Krakow": "Kraków",
    "Wroclaw": "Wrocław",
    "Warszawa": "Warszawa",
    "Gdansk": "Gdańsk",
    "Poznan": "Poznań",
    "Lodz": "Łódź",
    "Szczecin": "Szczecin",
    "Lublin": "Lublin",
    "Katowice": "Katowice",
    "Bialystok": "Białystok",
    "Rzeszow": "Rzeszów",
    "Torun": "Toruń",
    "Bydgoszcz": "Bydgoszcz",
    "Opole": "Opole",
    "Kielce": "Kielce",
    "Olsztyn": "Olsztyn",
    "GorzowWielkopolski": "Gorzów Wielkopolski",
    "ZielonaGora": "Zielona Góra",
}
REGION_ALIASES = {}
for _enum_name, _display_name in REGION_DISPLAY_PL.items():
    REGION_ALIASES[_enum_name] = _enum_name
    REGION_ALIASES[_display_name] = _enum_name

VARIANT_NAMES = ["łagodny", "zrównoważony", "odważny"]


def _now_iso():
    return datetime.now().astimezone().isoformat(timespec="seconds")


def _today_iso():
    return datetime.now().date().isoformat()


def _clamp(value, low, high):
    return max(low, min(high, value))


def _round(value, digits=4):
    return round(float(value), digits)


def _fold(text):
    """Małe litery bez polskich znaków — do dopasowania twierdzeń tekstowych."""
    normalized = unicodedata.normalize("NFKD", str(text or ""))
    ascii_text = "".join(ch for ch in normalized if not unicodedata.combining(ch))
    return ascii_text.lower()


def _clean_text(text, max_len=500):
    text = re.sub(r"\s+", " ", str(text or "")).strip()
    return text[:max_len]


def _region_display(region):
    return REGION_DISPLAY_PL.get(region, str(region or "Meta Universum"))


def normalize_region(raw):
    if raw is None:
        return None
    text = str(raw).strip()
    if "::" in text:
        text = text.rsplit("::", 1)[-1]
    if text in REGION_ALIASES:
        return REGION_ALIASES[text]
    folded = _fold(text)
    for enum_name, display_name in REGION_DISPLAY_PL.items():
        if folded in {_fold(enum_name), _fold(display_name)}:
            return enum_name
    return None


def _region_from_text(text):
    folded = _fold(text)
    # Dłuższe nazwy najpierw, żeby np. Zielona Góra nie przegrała z krótszym aliasem.
    candidates = []
    for enum_name, display_name in REGION_DISPLAY_PL.items():
        candidates.append((len(_fold(display_name)), enum_name, _fold(display_name)))
        candidates.append((len(_fold(enum_name)), enum_name, _fold(enum_name)))
    for _, enum_name, needle in sorted(candidates, reverse=True):
        if needle and needle in folded:
            return enum_name
    return None


def _species_from_text(state, text):
    folded = _fold(text)
    species = [s for s in state.get("species", []) if isinstance(s, dict)]
    for item in species:
        if _fold(item.get("name")) in folded:
            return item.get("name")
    keyword_map = {
        "wilk": "Neonowy wilk",
        "wilki": "Neonowy wilk",
        "golem": "Rdzawy golem",
        "swietlik": "Świetlik runiczny",
        "świetlik": "Świetlik runiczny",
        "kruk": "Kruk runiczny",
        "kruki": "Kruk runiczny",
        "jelen": "Neonowy jeleń",
        "pajak": "Rdzawy pająk",
        "upi": "Mglisty upiór",
    }
    for keyword, name in keyword_map.items():
        if keyword in folded:
            return name
    return None


def _region_state(state, region):
    for item in state.get("regions", []):
        if isinstance(item, dict) and item.get("region") == region:
            return item
    return None


def _species_state(state, species_name):
    for item in state.get("species", []):
        if isinstance(item, dict) and item.get("name") == species_name:
            return item
    return None


def _fate_path(morality):
    if morality >= 30.0:
        return "Pure"
    if morality <= -30.0:
        return "Guilty"
    return "Neutral"


def _fate_path_pl(path):
    return {"Pure": "czysty", "Neutral": "neutralny", "Guilty": "winny"}.get(path, str(path))


def _decision_use(claim):
    status = claim.get("status")
    verdict = (claim.get("verification") or {}).get("verdict")
    if status == STATUS_VERIFIED and verdict in (VERDICT_SUPPORTED, VERDICT_PARTIALLY_SUPPORTED):
        return {
            "allowed": True,
            "mode": "verified",
            "reason": "Twierdzenie przeszło krytykę i weryfikację dowodów.",
        }
    if status == STATUS_CORRECTED:
        return {
            "allowed": False,
            "mode": "blocked_use_correction",
            "reason": "Oryginalne twierdzenie zostało poprawione; decyzji wolno użyć tylko na podstawie poprawionej wersji.",
        }
    if status == STATUS_REJECTED:
        return {
            "allowed": False,
            "mode": "blocked",
            "reason": "Twierdzenie zostało odrzucone po weryfikacji dowodów.",
        }
    return {
        "allowed": False,
        "allowed_as_hypothesis": True,
        "mode": "hypothesis_only",
        "reason": "Twierdzenie nie jest jeszcze zweryfikowane; wolno go użyć tylko jawnie jako hipotezy z oznaczoną niepewnością.",
    }


def _refresh_decision_use(claim):
    claim["decision_use"] = _decision_use(claim)
    claim["status_pl"] = STATUS_PL.get(claim.get("status"), claim.get("status"))
    return claim


def _history(claim, event, detail=None):
    claim.setdefault("history", []).append({
        "event": event,
        "timestamp": _now_iso(),
        "detail": detail,
    })
    claim["updated_at"] = _now_iso()


def _fingerprint(kind, subject, predicate, parameters, generation=None):
    raw = repr((kind, subject, predicate, parameters, generation)).encode("utf-8")
    return hashlib.sha256(raw).hexdigest()[:20]


def _claim_id(state, fingerprint):
    existing = {c.get("id") for c in state.get("sci", {}).get("claims", [])}
    base = f"sci_{fingerprint[:12]}"
    candidate = base
    suffix = 2
    while candidate in existing:
        candidate = f"{base}_{suffix}"
        suffix += 1
    return candidate


def _evidence(evidence_id, direction, source, description, strength, data=None):
    return {
        "id": evidence_id,
        "direction": direction,  # for / against / neutral
        "source": source,
        "description": description,
        "strength": _round(_clamp(float(strength), 0.0, 1.0)),
        "data": copy.deepcopy(data or {}),
        "timestamp": _now_iso(),
    }


def _critique(critique_id, kind, text, severity, strength, alternative=None):
    return {
        "id": critique_id,
        "type": kind,
        "text": text,
        "severity": severity,
        "strength": _round(_clamp(float(strength), 0.0, 1.0)),
        "alternative_explanation": alternative,
        "created_at": _now_iso(),
    }


def _append_evidence(claim, evidence):
    bucket = "evidence_for" if evidence["direction"] == "for" else (
        "evidence_against" if evidence["direction"] == "against" else "evidence_neutral")
    claim.setdefault(bucket, [])
    if all(item.get("id") != evidence["id"] for item in claim[bucket]):
        claim[bucket].append(evidence)
    claim[bucket] = claim[bucket][-EVIDENCE_PER_CLAIM_MAX:]


def _append_critique(claim, critique):
    claim.setdefault("critiques", [])
    if all(item.get("id") != critique["id"] for item in claim["critiques"]):
        claim["critiques"].append(critique)
    claim["critiques"] = claim["critiques"][-CRITIQUES_PER_CLAIM_MAX:]


def _evidence_balance(claim):
    score_for = sum(float(e.get("strength", 0.0)) for e in claim.get("evidence_for", []))
    score_against = sum(float(e.get("strength", 0.0)) for e in claim.get("evidence_against", []))
    total = score_for + score_against
    if total <= 0:
        return {"for": 0.0, "against": 0.0, "balance": 0.0, "strength": 0.0}
    return {
        "for": _round(score_for),
        "against": _round(score_against),
        "balance": _round((score_for - score_against) / total),
        "strength": _round(_clamp(total / 3.0, 0.0, 1.0)),
    }


def ensure_sci_state(state, contract=None, _generate=True):
    """Dodaje rejestr SCI do stanu NEON-a i formalizuje dawną samokrytykę."""
    changed = False
    sci = state.get("sci")
    if not isinstance(sci, dict):
        sci = {}
        state["sci"] = sci
        changed = True
    defaults = {
        "name": SCI_NAME,
        "version": SCI_VERSION,
        "definition": SCI_DEFINITION,
        "cycle": [
            "generowanie twierdzeń",
            "krytykowanie twierdzeń",
            "weryfikacja dowodów",
            "poprawianie błędów",
        ],
        "claims": [],
        "error_log": [],
        "cycle_log": [],
        "last_self_criticism": None,
        "last_cycle": None,
        "decision_policy": {
            "verified_claims_can_drive_decisions": True,
            "hypotheses_must_be_labeled": True,
            "admin_gets_uncertainty": True,
        },
    }
    for key, value in defaults.items():
        if key not in sci:
            sci[key] = copy.deepcopy(value)
            changed = True
    if sci.get("definition") != SCI_DEFINITION:
        sci["definition"] = SCI_DEFINITION
        changed = True
    for claim in sci.get("claims", []):
        if isinstance(claim, dict):
            before = copy.deepcopy(claim.get("decision_use"))
            _refresh_decision_use(claim)
            if claim.get("decision_use") != before:
                changed = True
    if _import_legacy_self_critiques(state):
        changed = True
    if _generate and generate_claims(state, contract=contract, limit=80):
        changed = True
    sci["claims"] = sci.get("claims", [])[-CLAIMS_MAX:]
    sci["error_log"] = sci.get("error_log", [])[-ERRORS_MAX:]
    sci["cycle_log"] = sci.get("cycle_log", [])[-CYCLE_LOG_MAX:]
    return changed


def _find_claim(state, claim_id=None, fingerprint=None):
    for claim in state.get("sci", {}).get("claims", []):
        if claim_id and claim.get("id") == claim_id:
            return claim
        if fingerprint and claim.get("fingerprint") == fingerprint:
            return claim
    return None


def _infer_claim_shape(state, text, payload):
    payload = payload if isinstance(payload, dict) else {}
    folded = _fold(text)
    kind = _clean_text(payload.get("kind") or payload.get("claim_kind") or "", 80) or None
    region = normalize_region(payload.get("region")) or _region_from_text(text)
    species = payload.get("species") or _species_from_text(state, text)
    player = payload.get("player") or payload.get("player_name")
    subject = payload.get("subject") if isinstance(payload.get("subject"), dict) else {}
    parameters = payload.get("parameters") if isinstance(payload.get("parameters"), dict) else {}

    if region:
        subject.setdefault("type", "region")
        subject.setdefault("region", region)
    if species:
        subject.setdefault("type", "species")
        subject.setdefault("species", species)
    if player:
        subject.setdefault("type", "player")
        subject.setdefault("player", str(player))

    predicate = _clean_text(payload.get("predicate") or "", 100) or None
    if not kind:
        danger_phrases = (
            "niebezpiecz", "zagro", "ryzyk", "wysoka aktywnosc sejsmiczna",
            "wysoką aktywność sejsmiczną", "silny wstrzas", "silny wstrząs",
            "wymagaja wzmocnien", "wymagają wzmocnień", "wstrzas jest mozliwy",
            "wstrząs jest możliwy")
        if region and any(phrase in folded for phrase in danger_phrases):
            kind = "region_danger"
        elif region and ("bezpiecz" in folded or "dom" in folded):
            kind = "region_safety"
        elif "wariant" in folded and ("ewoluc" in folded or any(_fold(v) in folded for v in VARIANT_NAMES)):
            kind = "evolution_variant"
        elif species and ("migru" in folded or "migrac" in folded or "przemieszcz" in folded):
            kind = "species_migration"
        elif species and ("lider" in folded or "najsilniejs" in folded or "najwyzsz" in folded):
            kind = "species_leader"
        elif species and ("nisz" in folded or "ochron" in folded or "wymar" in folded):
            kind = "species_niche"
        elif species and ("fitness" in folded or "rosnie" in folded or "spada" in folded or "slab" in folded):
            kind = "species_fitness"
        elif "karma" in folded or "karm" in folded:
            kind = "player_karma"
        elif player or "gracz" in folded or "czysty" in folded or "winny" in folded or "neutralny" in folded:
            kind = "player_morality"
        else:
            kind = "generic"

    if kind == "region_safety":
        predicate = predicate or "region_safe_for_homes"
        negated = any(phrase in folded for phrase in (
            "nie jest bezpiecz", "niebezpiecz", "nie jest w pelni bezpiecz", "nie jest w pełni bezpiecz"))
        parameters.setdefault("asserted_safe", not negated)
        parameters.setdefault("scope", "domy graczy")
    elif kind == "region_danger":
        predicate = predicate or "region_dangerous"
        parameters.setdefault("asserted_dangerous", "nie jest niebezpiecz" not in folded)
    elif kind == "species_migration":
        predicate = predicate or "species_migrating"
        direction = None
        for needle, value in (("zachod", "west"), ("wschod", "east"), ("polnoc", "north"), ("poludn", "south")):
            if needle in folded:
                direction = value
                break
        parameters.setdefault("direction", direction)
        parameters.setdefault("target_region", normalize_region(payload.get("target_region")) or parameters.get("target_region"))
    elif kind == "species_leader":
        predicate = predicate or "species_fitness_leader"
    elif kind == "species_niche":
        predicate = predicate or "species_needs_niche_guard"
    elif kind == "species_fitness":
        predicate = predicate or "species_fitness_trend"
        parameters.setdefault("asserted_trend", "down" if "spada" in folded or "slab" in folded else "up")
    elif kind == "player_karma":
        predicate = predicate or "player_karma_band"
        asserted_band = payload.get("karma_band") or parameters.get("asserted_karma_band")
        if not asserted_band:
            if "przeklet" in folded or "przeklęt" in folded:
                asserted_band = "cursed"
            elif "blogoslaw" in folded or "błogosław" in folded:
                asserted_band = "blessed"
            elif "zla" in folded or "zła" in folded:
                asserted_band = "bad"
            elif "dobra" in folded:
                asserted_band = "good"
            else:
                asserted_band = "neutral"
        parameters.setdefault("asserted_karma_band", asserted_band)
        if not player:
            match = re.search(r"gracz\w*\s+([A-Za-z0-9_\-]+)", str(text), flags=re.IGNORECASE)
            if match:
                player = match.group(1)
                subject["player"] = player
    elif kind == "player_morality":
        predicate = predicate or "player_fate_path"
        asserted = payload.get("fate_path") or parameters.get("asserted_fate_path")
        if not asserted:
            if "winny" in folded or "nieczyst" in folded:
                asserted = "Guilty"
            elif "neutral" in folded:
                asserted = "Neutral"
            elif "czyst" in folded or "niewinn" in folded:
                asserted = "Pure"
        parameters.setdefault("asserted_fate_path", asserted or "Neutral")
        if not player:
            match = re.search(r"gracz\s+([A-Za-z0-9_\-]+)", str(text), flags=re.IGNORECASE)
            if match:
                player = match.group(1)
                subject["player"] = player
    elif kind == "evolution_variant":
        predicate = predicate or "evolution_variant_best"
        variant_index = payload.get("variant_index", parameters.get("variant_index"))
        if variant_index is None:
            for index, name in enumerate(VARIANT_NAMES):
                if _fold(name) in folded:
                    variant_index = index
                    break
        try:
            variant_index = int(variant_index) if variant_index is not None else 1
        except (TypeError, ValueError):
            variant_index = 1
        parameters.setdefault("variant_index", _clamp(variant_index, 0, 2))
        parameters.setdefault("variant_name", VARIANT_NAMES[parameters["variant_index"]])
        parameters.setdefault("generation", int(payload.get("generation", state.get("generation", 0)) + 1))
    elif kind == "metaseed_seed":
        predicate = predicate or "metaseed_seed_improves_world_fitness"
        parameters.setdefault("seed_id", payload.get("seed_id") or parameters.get("seed_id"))
        parameters.setdefault("claimed_fitness",
                              payload.get("claimed_fitness", parameters.get("claimed_fitness")))
        parameters.setdefault("core_fitness",
                              payload.get("core_fitness", parameters.get("core_fitness")))
    else:
        predicate = predicate or "generic_claim"

    subject.setdefault("type", "world")
    return kind, subject, predicate, parameters


def add_claim(state, payload, contract=None, source_default="admin"):
    """Dodaje twierdzenie do rejestru SCI (bez automatycznej decyzji)."""
    ensure_sci_state(state, contract=contract, _generate=False)
    payload = payload if isinstance(payload, dict) else {}
    text = _clean_text(payload.get("text") or payload.get("claim") or payload.get("statement"))
    if not text:
        return {"ok": False, "error": "Brak treści twierdzenia (pole 'text')."}
    kind, subject, predicate, parameters = _infer_claim_shape(state, text, payload)
    generation = int(payload.get("generation", state.get("generation", 0)))
    fingerprint = _fingerprint(kind, subject, predicate, parameters, generation if kind == "evolution_variant" else None)
    existing = _find_claim(state, fingerprint=fingerprint)
    if existing and existing.get("status") not in (STATUS_REJECTED, STATUS_CORRECTED):
        return {"ok": True, "duplicate": True, "claim": copy.deepcopy(existing)}
    try:
        confidence = float(payload.get("confidence", 0.5))
    except (TypeError, ValueError):
        confidence = 0.5
    confidence = _round(_clamp(confidence, 0.05, 0.95))
    claim = {
        "id": _claim_id(state, fingerprint),
        "fingerprint": fingerprint,
        "text": text,
        "kind": kind,
        "subject": copy.deepcopy(subject),
        "predicate": predicate,
        "parameters": copy.deepcopy(parameters),
        "source": _clean_text(payload.get("source") or source_default, 80),
        "created_at": _now_iso(),
        "updated_at": _now_iso(),
        "generation": generation,
        "status": STATUS_HYPOTHESIS,
        "status_pl": STATUS_PL[STATUS_HYPOTHESIS],
        "confidence": confidence,
        "initial_confidence": confidence,
        "evidence_for": [],
        "evidence_against": [],
        "evidence_neutral": [],
        "critiques": [],
        "verification": None,
        "correction": None,
        "corrected_claim_id": None,
        "corrects_claim_id": payload.get("corrects_claim_id"),
        "self_criticism_sentence": None,
        "history": [],
    }
    _history(claim, "claim_generated", {"source": claim["source"]})
    _refresh_decision_use(claim)
    state["sci"]["claims"].append(claim)
    state["sci"]["claims"] = state["sci"]["claims"][-CLAIMS_MAX:]
    return {"ok": True, "duplicate": False, "claim": copy.deepcopy(claim)}


def _import_legacy_self_critiques(state):
    """Formaliza dawną samokrytykę ewolucji jako twierdzenia SCI."""
    sci = state.setdefault("sci", {})
    sci.setdefault("claims", [])
    changed = False
    critiques = []
    if isinstance(state.get("self_critique"), dict):
        critiques.append(state["self_critique"])
    for item in state.get("self_critique_history", []):
        if isinstance(item, dict) and item not in critiques:
            critiques.append(item)
    for critique in critiques:
        generation = critique.get("generation")
        chosen = critique.get("chosen") or critique.get("chosen_variant")
        chosen_index = critique.get("chosen_index")
        if chosen_index is None and chosen in VARIANT_NAMES:
            chosen_index = VARIANT_NAMES.index(chosen)
        if chosen_index is None:
            continue
        subject = {"type": "evolution", "generation": generation}
        parameters = {"variant_index": int(chosen_index), "variant_name": VARIANT_NAMES[int(chosen_index)], "generation": generation}
        fingerprint = _fingerprint("evolution_variant", subject, "evolution_variant_best", parameters, generation)
        if _find_claim(state, fingerprint=fingerprint):
            continue
        claim = {
            "id": _claim_id(state, fingerprint),
            "fingerprint": fingerprint,
            "text": f"Wariant {VARIANT_NAMES[int(chosen_index)]} był najlepszym wyborem ewolucji pokolenia {generation}.",
            "kind": "evolution_variant",
            "subject": subject,
            "predicate": "evolution_variant_best",
            "parameters": parameters,
            "source": "legacy_self_critique",
            "created_at": critique.get("timestamp") or _now_iso(),
            "updated_at": _now_iso(),
            "generation": generation,
            "status": STATUS_CRITICIZED,
            "status_pl": STATUS_PL[STATUS_CRITICIZED],
            "confidence": 0.58,
            "initial_confidence": 0.5,
            "evidence_for": [],
            "evidence_against": [],
            "evidence_neutral": [],
            "critiques": [],
            "verification": {
                "verdict": VERDICT_PARTIALLY_SUPPORTED,
                "method": "legacy_self_critique_import",
                "checked_at": _now_iso(),
                "evidence_strength": 0.55,
                "summary": "Dawna samokrytyka porównała warianty i ryzyka; SCI importuje ją jako twierdzenie częściowo wsparte projekcją, nie jako dowód wyniku po fakcie.",
            },
            "correction": None,
            "corrected_claim_id": None,
            "corrects_claim_id": None,
            "self_criticism_sentence": "Samokrytyka: dawny wybór wariantu był decyzją pod niepewnością, więc SCI zapisuje go jako twierdzenie częściowo wsparte, a nie pewną wiedzę.",
            "history": [{"event": "legacy_self_critique_imported", "timestamp": _now_iso(), "detail": {"generation": generation}}],
        }
        for variant in critique.get("variants", []):
            if not isinstance(variant, dict):
                continue
            for risk in variant.get("risks", []) or []:
                _append_critique(claim, _critique(
                    f"legacy_{generation}_{variant.get('index')}_{len(claim['critiques']) + 1}",
                    "legacy_variant_risk",
                    str(risk),
                    "medium",
                    0.45,
                    "Inny wariant mógł lepiej równoważyć rozwój i bezpieczeństwo w dłuższym horyzoncie.",
                ))
        _append_evidence(claim, _evidence(
            f"legacy_projection_{generation}",
            "for",
            "legacy_self_critique",
            "Dawna samokrytyka NEON-a porównała warianty ewolucji przed decyzją.",
            0.55,
            {"chosen": chosen, "reason": critique.get("reason")},
        ))
        claim["status"] = STATUS_VERIFIED
        _refresh_decision_use(claim)
        sci["claims"].append(claim)
        changed = True
    return changed


def generate_claims(state, contract=None, limit=80):
    """Generator twierdzeń NEON-a z bieżących danych świata."""
    sci = state.get("sci")
    if not isinstance(sci, dict):
        return False
    sci.setdefault("claims", [])
    created = 0

    def create(text, payload, confidence=0.55):
        nonlocal created
        if created >= limit:
            return
        payload = dict(payload or {})
        payload["text"] = text
        payload.setdefault("source", "NEON")
        payload.setdefault("confidence", confidence)
        result = add_claim(state, payload, contract=contract, source_default="NEON")
        if result.get("ok") and not result.get("duplicate"):
            created += 1

    for region in state.get("regions", []):
        if not isinstance(region, dict):
            continue
        name = region.get("region")
        display = _region_display(name)
        seismic = int(region.get("seismic_activity", 0))
        if seismic <= 0:
            create(
                f"{display} jest bezpieczny dla domów.",
                {"kind": "region_safety", "region": name, "parameters": {"asserted_safe": True}},
                0.68,
            )
        else:
            create(
                f"{display} nie jest w pełni bezpieczny dla domów.",
                {"kind": "region_safety", "region": name, "parameters": {"asserted_safe": False}},
                0.68,
            )
        if int(region.get("danger", 0)) >= 4:
            create(
                f"{display} jest niebezpieczny dla nieprzygotowanych graczy.",
                {"kind": "region_danger", "region": name, "parameters": {"asserted_dangerous": True}},
                0.58,
            )

    species = [s for s in state.get("species", []) if isinstance(s, dict)]
    if species:
        leader = max(species, key=lambda s: float(s.get("fitness", 1.0)))
        create(
            f"{leader['name']} jest liderem fitness świata.",
            {"kind": "species_leader", "species": leader["name"]},
            0.72,
        )
        weakest = min(species, key=lambda s: float(s.get("fitness", 1.0)))
        if float(weakest.get("fitness", 1.0)) < 0.85:
            create(
                f"{weakest['name']} wymaga ochrony niszy.",
                {"kind": "species_niche", "species": weakest["name"]},
                0.62,
            )

    event = state.get("event") or {}
    if event.get("title") == "Migracja stworzeń":
        create(
            f"Stada migrują w stronę regionu {_region_display(event.get('region'))}.",
            {
                "kind": "species_migration",
                "species": "Neonowy wilk",
                "parameters": {"target_region": event.get("region")},
            },
            0.52,
        )

    for player, record in (state.get("players") or {}).items():
        if not isinstance(record, dict):
            continue
        path = record.get("fate_path") or _fate_path(float(record.get("morality", 0.0)))
        create(
            f"Gracz {player} jest {_fate_path_pl(path)} według czynów znanych NEON-owi.",
            {
                "kind": "player_morality",
                "player": player,
                "parameters": {"asserted_fate_path": path},
            },
            0.6,
        )

    critique = state.get("self_critique") or {}
    chosen_index = critique.get("chosen_index")
    if chosen_index is not None:
        generation = critique.get("generation", state.get("generation", 0))
        create(
            f"Wariant {VARIANT_NAMES[int(chosen_index)]} był najlepszym wyborem ewolucji pokolenia {generation}.",
            {
                "kind": "evolution_variant",
                "generation": generation,
                "parameters": {"variant_index": int(chosen_index), "generation": generation},
            },
            0.58,
        )
    return created > 0


def _historical_snapshots(state):
    qbrain4d.ensure_qbrain_state(state)
    return [
        entry for entry in state.get("qbrain", {}).get("timeline", [])
        if isinstance(entry, dict) and entry.get("kind") == "snapshot" and entry.get("complete")
    ]


def _region_history(state, region):
    history = []
    for snapshot in _historical_snapshots(state):
        for item in snapshot.get("space", {}).get("regions", []):
            if item.get("region") == region:
                history.append({
                    "generation": snapshot.get("t", {}).get("generation"),
                    "seismic_activity": int(item.get("seismic_activity", 0)),
                    "danger": int(item.get("danger", 0)),
                    "magic_level": int(item.get("magic_level", 0)),
                    "vegetation": int(item.get("vegetation", 0)),
                })
    return history


def _species_history(state, species_name):
    history = []
    for snapshot in _historical_snapshots(state):
        for item in snapshot.get("space", {}).get("species", []):
            if item.get("name") == species_name:
                history.append({
                    "generation": snapshot.get("t", {}).get("generation"),
                    "fitness": float(item.get("fitness", 1.0)),
                    "traits": list(item.get("traits", [])),
                })
    return history


def _forecast_region(state, region, contract=None):
    try:
        forecast = qbrain4d.forecast(state, horizon_generations=5, horizon_days=7, contract=contract)
    except Exception:
        return None, None
    for item in forecast.get("regions", []):
        if item.get("region") == region:
            return item, forecast
    return None, forecast


def _qpy_conflict_evidence(state, claim):
    try:
        qpy_spatial.ensure_qpy_state(state)
        conflicts = qpy_spatial.detect_conflicts(state)
    except Exception as exc:
        return _evidence(
            "qpy_unavailable",
            "neutral",
            "QPY SPATIAL",
            f"QPY SPATIAL nie dostarczyło dowodu regułowego: {exc}",
            0.1,
            {},
        )
    errors = [c for c in conflicts if c.get("severity") == "error"]
    warnings = [c for c in conflicts if c.get("severity") == "warning"]
    if errors:
        return _evidence(
            "qpy_conflicts_error",
            "against",
            "QPY SPATIAL",
            f"Program przestrzenny NEON-a ma {len(errors)} błędów regułowych; twierdzenie oparte o reguły świata wymaga ostrożności.",
            0.55,
            {"errors": errors[:3], "warnings": len(warnings)},
        )
    return _evidence(
        "qpy_no_rule_errors",
        "for",
        "QPY SPATIAL",
        "Program przestrzenny NEON-a nie ma błędów regułowych blokujących to twierdzenie.",
        0.28,
        {"warnings": len(warnings), "conflict_count": len(conflicts)},
    )


def critique_claim(state, claim_id=None, payload=None, contract=None):
    """Krytyk SCI: NEON atakuje własne twierdzenie przed decyzją."""
    ensure_sci_state(state, contract=contract)
    if not claim_id and payload:
        added = add_claim(state, payload, contract=contract)
        if not added.get("ok"):
            return added
        claim_id = added["claim"]["id"]
    claim = _find_claim(state, claim_id=claim_id)
    if not claim:
        return {"ok": False, "error": f"Nie znaleziono twierdzenia: {claim_id}"}
    kind = claim.get("kind")
    subject = claim.get("subject") or {}
    parameters = claim.get("parameters") or {}
    region = subject.get("region") or parameters.get("region")
    species = subject.get("species") or parameters.get("species")
    player = subject.get("player") or parameters.get("player")
    critiques = []

    def add(kind_name, text, severity, strength, alternative=None):
        critique = _critique(
            f"critique_{claim['id']}_{kind_name}_{len(claim.get('critiques', [])) + len(critiques) + 1}",
            kind_name,
            text,
            severity,
            strength,
            alternative,
        )
        critiques.append(critique)
        _append_critique(claim, critique)

    add(
        "missing_evidence",
        "Twierdzenie nie może stać się decyzją tylko dlatego, że brzmi przekonująco; wymaga jawnych dowodów z danych świata.",
        "medium",
        0.35,
        "NEON może pomylić korelację z przyczyną albo pojedynczy stan świata z trwałą regułą.",
    )
    add(
        "scope",
        "Zakres twierdzenia musi być ograniczony do regionu, gatunku, gracza albo pokolenia, którego dotyczy; uogólnienie na cały świat byłoby błędem.",
        "medium",
        0.3,
        "Twierdzenie może być prawdziwe lokalnie, ale fałszywe w innym regionie lub czasie.",
    )

    if kind == "region_safety":
        region_state = _region_state(state, region) or {}
        seismic = int(region_state.get("seismic_activity", 0))
        danger = int(region_state.get("danger", 0))
        asserted_safe = bool(parameters.get("asserted_safe", True))
        display = _region_display(region)
        if asserted_safe and seismic > 0:
            add(
                "counterexample_seismic",
                f"Kontrprzykład: {display} ma aktywność sejsmiczną {seismic}/10, więc nie może być w pełni bezpieczny dla domów.",
                "critical",
                0.9,
                "Region może być względnie spokojny między wstrząsami, ale bezpieczeństwo warunkowe to nie pełne bezpieczeństwo.",
            )
        if asserted_safe and danger >= 5:
            add(
                "danger_not_only_seismic",
                f"Bezpieczeństwo domów to nie tylko sejsmika: zagrożenie regionu {display} wynosi {danger}/10.",
                "high",
                0.55,
                "Dom może przetrwać wstrząsy, ale nadal być zagrożony stworzeniami lub ruinami.",
            )
        if not asserted_safe and seismic <= 0:
            add(
                "counterexample_safe_region",
                f"Kontrprzykład: {display} ma sejsmikę 0/10, więc twierdzenie o braku pełnego bezpieczeństwa sejsmicznego jest słabe.",
                "high",
                0.65,
                "Inne zagrożenia mogą istnieć, ale nie są trzęsieniami ziemi.",
            )
        history = _region_history(state, region)
        if len(history) < 2:
            add(
                "thin_history",
                "Historia regionu na osi Q-BRAIN jest krótka; brak dawnych wstrząsów nie dowodzi przyszłego bezpieczeństwa.",
                "medium",
                0.4,
                "Przyszła aktywność sejsmiczna może się przesunąć w ewolucji NEON-a.",
            )
    elif kind == "region_danger":
        region_state = _region_state(state, region) or {}
        danger = int(region_state.get("danger", 0))
        seismic = int(region_state.get("seismic_activity", 0))
        if danger < 5 and seismic < 5:
            add(
                "weak_danger_evidence",
                f"Zagrożenie {_region_display(region)} wynosi {danger}/10, a sejsmika {seismic}/10; słowo „niebezpieczny” wymaga doprecyzowania, dla kogo i w jakich warunkach.",
                "high",
                0.55,
                "Region może być niebezpieczny dla nieprzygotowanych graczy, ale nie dla graczy ze schronieniem i artefaktami.",
            )
    elif kind == "species_migration":
        add(
            "model_not_observation",
            "Migracja jest wnioskiem z cech gatunku i poziomów regionów, a nie bezpośrednią obserwacją pozycji każdego stworzenia.",
            "high",
            0.6,
            "Stada mogą pozostać przy lokalnych schronieniach mimo presji migracyjnej modelu.",
        )
        if (state.get("event") or {}).get("title") != "Migracja stworzeń":
            add(
                "no_migration_event",
                "Bieżące wydarzenie świata nie potwierdza migracji stworzeń.",
                "medium",
                0.4,
                "Migracja może być cicha i niewidoczna w wydarzeniu dnia.",
            )
    elif kind in ("species_leader", "species_niche", "species_fitness"):
        history = _species_history(state, species)
        if len(history) < 2:
            add(
                "thin_species_history",
                "Historia fitness gatunku jest zbyt krótka, by pewnie mówić o trendzie lub trwałej przewadze.",
                "high",
                0.55,
                "Jedno pokolenie może być szumem mutacyjnym, a nie trwałą zmianą.",
            )
        add(
            "fitness_not_ecology",
            "Fitness jest miarą modelu ewolucji, a nie pełnym opisem ekologii gatunku.",
            "medium",
            0.35,
            "Gatunek o niższym fitness może przetrwać dzięki niszy, której model nie widzi wprost.",
        )
    elif kind == "player_morality":
        record = (state.get("players") or {}).get(player or "", {})
        deed_count = int(record.get("deed_count", 0)) if isinstance(record, dict) else 0
        morality = float(record.get("morality", 0.0)) if isinstance(record, dict) else 0.0
        if deed_count < 3:
            add(
                "small_deed_sample",
                f"Ocena gracza opiera się na {deed_count} czynach; mała próbka nie uzasadnia twardej etykiety moralnej.",
                "high",
                0.6,
                "Gracz mógł działać pod przymusem, w obronie albo bez świadków; NEON zna czyny, ale kontekst bywa niepełny.",
            )
        if abs(abs(morality) - 30.0) <= 5.0:
            add(
                "threshold_proximity",
                f"Moralność {morality:.1f} jest blisko progu ścieżki losu; jeden czyn może zmienić klasyfikację.",
                "medium",
                0.45,
                "Ścieżka losu jest progiem gry, a nie pełną psychologią człowieka.",
            )
    elif kind == "evolution_variant":
        add(
            "projection_uncertainty",
            "Wybór wariantu opiera się na projekcji Q-BRAIN w zmiennej czasu t; projekcja nie jest gwarancją przyszłości.",
            "high",
            0.6,
            "Decyzje graczy, rzadkie wydarzenia i błędy modelu mogą zmienić trajektorię świata.",
        )
        add(
            "legacy_score_conflict",
            "Jednokrokowy scoring wariantu może wskazywać inny wybór niż projekcja wielopokoleniowa; NEON musi wyjaśnić konflikt, zamiast ukrywać go za wynikiem.",
            "medium",
            0.45,
            "Wariant najlepszy na jeden krok może być gorszy po kilku pokoleniach.",
        )
    else:
        add(
            "unmeasurable_predicate",
            "Twierdzenie ogólne nie ma jeszcze mierzalnego predykatu, więc weryfikator nie może go uczciwie potwierdzić.",
            "critical",
            0.75,
            "Po doprecyzowaniu podmiotu, zakresu i miary twierdzenie może stać się sprawdzalne.",
        )

    total_strength = sum(float(c["strength"]) for c in critiques)
    claim["confidence"] = _round(_clamp(float(claim.get("confidence", 0.5)) - min(0.35, total_strength * 0.08), 0.05, 0.95))
    if claim.get("status") in (STATUS_HYPOTHESIS, STATUS_VERIFIED):
        claim["status"] = STATUS_CRITICIZED
    _history(claim, "claim_critiqued", {"critique_count": len(critiques)})
    _refresh_decision_use(claim)
    sentence = (
        f"Samokrytyka: poddałem twierdzenie „{claim['text']}” krytyce i obniżyłem jego pewność do {claim['confidence']:.2f}, "
        "bo decyzja bez kontrprzykładów byłaby pychą, nie inteligencją."
    )
    claim["self_criticism_sentence"] = sentence
    state["sci"]["last_self_criticism"] = sentence
    return {
        "ok": True,
        "claim": copy.deepcopy(claim),
        "critiques": critiques,
        "self_criticism_sentence": sentence,
        "decision_use": copy.deepcopy(claim["decision_use"]),
    }


def _make_correction(state, claim, corrected_text, corrected_payload, confidence, lesson, algorithm_adjustment=None):
    corrected_payload = dict(corrected_payload or {})
    corrected_payload["text"] = corrected_text
    corrected_payload.setdefault("source", "SCI correction")
    corrected_payload.setdefault("confidence", confidence)
    corrected_payload["corrects_claim_id"] = claim["id"]
    result = add_claim(state, corrected_payload, source_default="SCI correction")
    corrected = _find_claim(state, claim_id=result.get("claim", {}).get("id")) if result.get("ok") else None
    if corrected:
        if corrected.get("text") != corrected_text:
            corrected["text"] = corrected_text
            _history(corrected, "claim_text_refined_by_correction", {"corrects_claim_id": claim["id"]})
        corrected["status"] = STATUS_VERIFIED
        corrected["verification"] = {
            "verdict": VERDICT_SUPPORTED,
            "method": "sci_correction_from_evidence",
            "checked_at": _now_iso(),
            "evidence_strength": _round(_clamp(confidence, 0.0, 1.0)),
            "summary": "Poprawione twierdzenie powstało z dowodów, które obaliły wersję pierwotną.",
        }
        _append_evidence(corrected, _evidence(
            f"correction_source_{claim['id']}",
            "for",
            "SCI",
            f"Poprawka zastępuje twierdzenie {claim['id']} po jego krytyce i weryfikacji.",
            _clamp(confidence, 0.1, 1.0),
            {"corrects_claim_id": claim["id"]},
        ))
        _history(corrected, "claim_corrected_version_created", {"corrects_claim_id": claim["id"]})
        _refresh_decision_use(corrected)
        claim["corrected_claim_id"] = corrected["id"]
    error = {
        "id": f"sci_error_{len(state['sci'].get('error_log', [])) + 1}",
        "claim_id": claim["id"],
        "original_claim": claim["text"],
        "error_type": "refuted_claim",
        "detected_by": "SCI verifier",
        "evidence": copy.deepcopy((claim.get("verification") or {}).get("evidence_summary", [])),
        "correction": corrected_text,
        "corrected_claim_id": corrected["id"] if corrected else None,
        "lesson": lesson,
        "algorithm_adjustment": copy.deepcopy(algorithm_adjustment),
        "severity": "medium",
        "generation": int(state.get("generation", 0)),
        "timestamp": _now_iso(),
    }
    state["sci"].setdefault("error_log", []).append(error)
    state["sci"]["error_log"] = state["sci"]["error_log"][-ERRORS_MAX:]
    if algorithm_adjustment:
        state.setdefault("algorithm_adjustments", []).append(copy.deepcopy(algorithm_adjustment))
    claim["correction"] = {
        "corrected_text": corrected_text,
        "corrected_claim_id": corrected["id"] if corrected else None,
        "lesson": lesson,
        "algorithm_adjustment": copy.deepcopy(algorithm_adjustment),
        "created_at": _now_iso(),
    }
    return corrected, error


def _algorithm_adjustment(code, change, justification, generation):
    return {
        "generation": int(generation),
        "date": _today_iso(),
        "timestamp": _now_iso(),
        "parameter": code,
        "change": change,
        "adjustment": f"{code}: {change}",
        "justification": justification,
        "source": "Self-Critical Intelligence",
    }


def _verify_region_safety(state, claim, contract=None):
    region = (claim.get("subject") or {}).get("region")
    region_state = _region_state(state, region) or {}
    display = _region_display(region)
    seismic = int(region_state.get("seismic_activity", 0))
    danger = int(region_state.get("danger", 0))
    vegetation = int(region_state.get("vegetation", 0))
    asserted_safe = bool((claim.get("parameters") or {}).get("asserted_safe", True))
    forecast_region, forecast = _forecast_region(state, region, contract=contract)
    seismic_forecast = (forecast_region or {}).get("seismic", {})
    p_any = float(seismic_forecast.get("probability_any_quake", 0.0))
    p_strong = float(seismic_forecast.get("probability_strong_quake", 0.0))
    expected_magnitude = float(seismic_forecast.get("expected_magnitude", 0.0))
    history = _region_history(state, region)
    max_historical_seismic = max([h["seismic_activity"] for h in history], default=seismic)
    last_quake = state.get("last_earthquake") or {}
    evidence = []

    if seismic <= 0:
        evidence.append(_evidence(
            "region_seismic_zero",
            "for" if asserted_safe else "against",
            "world-state",
            f"{display} ma aktywność sejsmiczną 0/10; region bezpieczny sejsmicznie nie generuje trzęsień.",
            0.9,
            {"region": region, "seismic_activity": seismic},
        ))
    else:
        evidence.append(_evidence(
            "region_seismic_positive",
            "against" if asserted_safe else "for",
            "world-state",
            f"{display} ma aktywność sejsmiczną {seismic}/10; pełne bezpieczeństwo domów jest fałszywe w strefie sejsmicznej.",
            _clamp(0.62 + seismic * 0.035, 0.62, 0.95),
            {"region": region, "seismic_activity": seismic},
        ))
    if danger >= 5:
        evidence.append(_evidence(
            "region_danger_high",
            "against" if asserted_safe else "for",
            "world-state",
            f"Zagrożenie regionu {display} wynosi {danger}/10, więc bezpieczeństwo domów wymaga dodatkowych warunków.",
            0.45,
            {"danger": danger, "vegetation": vegetation},
        ))
    if last_quake.get("region") == region:
        evidence.append(_evidence(
            "last_earthquake_region",
            "against" if asserted_safe else "for",
            "world-state.last_earthquake",
            f"Ostatnie zapisane trzęsienie dotyczy regionu {display} (magnituda {last_quake.get('magnitude')}).",
            0.7,
            {"last_earthquake": last_quake},
        ))
    if forecast_region:
        direction = "for" if (asserted_safe and p_strong < 0.05) or (not asserted_safe and p_any >= 0.2) else "against"
        evidence.append(_evidence(
            "qbrain_seismic_forecast",
            direction,
            "Q-BRAIN 4D forecast",
            (
                f"Q-BRAIN prognozuje dla regionu {display}: prawdopodobieństwo wstrząsu {p_any:.2f}, "
                f"silnego wstrząsu {p_strong:.2f}, oczekiwana magnituda {expected_magnitude:.1f}."
            ),
            _clamp(0.35 + max(p_any, p_strong) * 0.45, 0.35, 0.8),
            {"seismic": seismic_forecast, "horizon_generations": (forecast or {}).get("horizon_generations")},
        ))
    evidence.append(_evidence(
        "region_history",
        "neutral",
        "Q-BRAIN 4D timeline",
        f"Historia regionu {display} zawiera {len(history)} snapshotów; maksymalna historyczna sejsmika: {max_historical_seismic}/10.",
        0.3,
        {"snapshots": len(history), "max_historical_seismic": max_historical_seismic},
    ))
    evidence.append(_qpy_conflict_evidence(state, claim))
    for item in evidence:
        _append_evidence(claim, item)

    if asserted_safe and seismic > 0:
        verdict = VERDICT_REFUTED
        confidence = _clamp(0.18 - seismic * 0.01 - p_strong * 0.05, 0.05, 0.2)
        summary = f"{display} nie jest w pełni bezpieczny dla domów, bo jest regionem sejsmicznym ({seismic}/10)."
    elif asserted_safe and seismic <= 0 and danger < 7:
        verdict = VERDICT_SUPPORTED
        confidence = 0.86 if region in {"BielskoBiala", "Wroclaw"} else 0.78
        summary = f"{display} jest bezpieczny sejsmicznie dla domów; inne zagrożenia świata nadal wymagają zwykłej ostrożności."
    elif not asserted_safe and seismic > 0:
        verdict = VERDICT_SUPPORTED
        confidence = _clamp(0.72 + seismic * 0.02, 0.72, 0.9)
        summary = f"Twierdzenie o braku pełnego bezpieczeństwa regionu {display} jest wsparte aktywnością sejsmiczną {seismic}/10."
    elif not asserted_safe and seismic <= 0:
        verdict = VERDICT_REFUTED
        confidence = 0.16
        summary = f"{display} jest regionem bezpiecznym sejsmicznie, więc twierdzenie o braku pełnego bezpieczeństwa sejsmicznego jest fałszywe."
    else:
        verdict = VERDICT_PARTIALLY_SUPPORTED
        confidence = 0.48
        summary = f"Bezpieczeństwo regionu {display} jest warunkowe i zależy od zagrożeń innych niż sejsmika."

    correction = None
    error = None
    if verdict == VERDICT_REFUTED:
        if seismic > 0:
            corrected_text = (
                f"{display} nie jest w pełni bezpieczny dla domów: aktywność sejsmiczna {seismic}/10 oznacza ryzyko wstrząsów; "
                "domy wymagają wzmocnień antysejsmicznych i napraw, a pełne bezpieczeństwo sejsmiczne dają regiony z sejsmiką 0."
            )
        else:
            corrected_text = (
                f"{display} jest bezpieczny sejsmicznie dla domów (sejsmika 0/10); "
                "pozostałe zagrożenia świata trzeba oceniać osobno."
            )
        adjustment = _algorithm_adjustment(
            "sci_region_safety_guard",
            "twierdzenia o pełnym bezpieczeństwie domów wymagają seismic_activity=0",
            "SCI obaliło twierdzenie o bezpieczeństwie regionu sejsmicznego; NEON nie może nazywać strefy sejsmicznej w pełni bezpieczną dla domów.",
            state.get("generation", 0),
        )
        correction, error = _make_correction(
            state,
            claim,
            corrected_text,
            {"kind": "region_safety", "region": region, "parameters": {"asserted_safe": seismic <= 0}},
            0.88,
            "Bezpieczeństwo domu trzeba rozdzielać na sejsmiczne i pozostałe zagrożenia; strefa sejsmiczna nigdy nie jest „w pełni bezpieczna”.",
            adjustment,
        )
    return verdict, confidence, summary, correction, error, evidence


def _verify_region_danger(state, claim, contract=None):
    region = (claim.get("subject") or {}).get("region")
    region_state = _region_state(state, region) or {}
    display = _region_display(region)
    danger = int(region_state.get("danger", 0))
    seismic = int(region_state.get("seismic_activity", 0))
    asserted = bool((claim.get("parameters") or {}).get("asserted_dangerous", True))
    forecast_region, _ = _forecast_region(state, region, contract=contract)
    p_any = float((forecast_region or {}).get("seismic", {}).get("probability_any_quake", 0.0))
    evidence = [
        _evidence(
            "region_danger_level",
            "for" if (asserted and danger >= 5) or (not asserted and danger < 5) else "against",
            "world-state",
            f"Zagrożenie regionu {display} wynosi {danger}/10, a sejsmika {seismic}/10.",
            0.65,
            {"danger": danger, "seismic_activity": seismic},
        ),
        _evidence(
            "qbrain_region_danger_forecast",
            "for" if (asserted and p_any >= 0.25) or (not asserted and p_any < 0.25) else "against",
            "Q-BRAIN 4D forecast",
            f"Prognoza wstrząsu dla regionu {display}: {p_any:.2f}.",
            0.4,
            {"probability_any_quake": p_any},
        ),
        _qpy_conflict_evidence(state, claim),
    ]
    for item in evidence:
        _append_evidence(claim, item)
    dangerous = danger >= 5 or seismic >= 5 or p_any >= 0.45
    if asserted and dangerous:
        return VERDICT_SUPPORTED, 0.76, f"{display} jest niebezpieczny w mierzalnym sensie: zagrożenie {danger}/10, sejsmika {seismic}/10.", None, None, evidence
    if asserted and not dangerous:
        corrected_text = f"{display} ma zagrożenie {danger}/10 i sejsmikę {seismic}/10; jest ryzykowny głównie dla nieprzygotowanych graczy, a nie skrajnie niebezpieczny dla wszystkich."
        correction, error = _make_correction(
            state, claim, corrected_text,
            {"kind": "region_danger", "region": region, "parameters": {"asserted_dangerous": False}},
            0.8,
            "Słowo „niebezpieczny” wymaga progu i kontekstu gracza.",
            _algorithm_adjustment("sci_danger_threshold", "etykieta niebezpieczeństwa wymaga danger>=5, seismic>=5 albo wysokiej prognozy Q-BRAIN", "SCI zawęziło zbyt szerokie twierdzenie o niebezpieczeństwie regionu.", state.get("generation", 0)),
        )
        return VERDICT_REFUTED, 0.18, f"Twierdzenie o niebezpieczeństwie regionu {display} było zbyt szerokie.", correction, error, evidence
    if not asserted and not dangerous:
        return VERDICT_SUPPORTED, 0.72, f"{display} nie przekracza progu wysokiego niebezpieczeństwa.", None, None, evidence
    return VERDICT_PARTIALLY_SUPPORTED, 0.5, f"Niebezpieczeństwo regionu {display} jest warunkowe.", None, None, evidence


def _verify_species_migration(state, claim, contract=None):
    species = (claim.get("subject") or {}).get("species") or "Neonowy wilk"
    target_region = (claim.get("parameters") or {}).get("target_region")
    forecast = qbrain4d.forecast(state, horizon_generations=5, horizon_days=7, contract=contract)
    migration = next((m for m in forecast.get("species_migrations", []) if m.get("species") == species), None)
    event = state.get("event") or {}
    evidence = []
    if migration:
        likelihood = float(migration.get("movement_likelihood", 0.0))
        projected = migration.get("projected_region")
        direction = "for" if likelihood >= 0.35 and (not target_region or target_region == projected) else "against"
        evidence.append(_evidence(
            "qbrain_migration_forecast",
            direction,
            "Q-BRAIN 4D forecast",
            (
                f"Q-BRAIN wnioskuje migrację gatunku {species}: {migration.get('model_inferred_current_region_pl')} -> "
                f"{migration.get('projected_region_pl')} z prawdopodobieństwem ruchu {likelihood:.2f}."
            ),
            _clamp(0.3 + likelihood * 0.45, 0.3, 0.75),
            migration,
        ))
    if event.get("title") == "Migracja stworzeń":
        evidence.append(_evidence(
            "migration_event",
            "for",
            "world-state.event",
            f"Wydarzenie świata to Migracja stworzeń ({_region_display(event.get('region'))}).",
            0.5,
            event,
        ))
    evidence.append(_evidence(
        "migration_observation_limit",
        "against",
        "SCI",
        "Rdzeń nie obserwuje pozycji każdego stworzenia; migracja jest wnioskiem modelu, nie bezpośrednim pomiarem.",
        0.45,
        {},
    ))
    for item in evidence:
        _append_evidence(claim, item)
    likelihood = float((migration or {}).get("movement_likelihood", 0.0))
    projected = (migration or {}).get("projected_region")
    if migration and likelihood >= 0.55 and (not target_region or target_region == projected):
        return VERDICT_PARTIALLY_SUPPORTED, 0.64, f"Migracja gatunku {species} jest prawdopodobna według Q-BRAIN, ale pozostaje wnioskiem modelu.", None, None, evidence
    if migration and likelihood < 0.25:
        corrected_text = f"Q-BRAIN nie potwierdza silnej migracji gatunku {species}; prawdopodobieństwo ruchu wynosi {likelihood:.2f}, więc NEON powinien mówić o presji migracyjnej, nie o pewnej migracji."
        correction, error = _make_correction(
            state, claim, corrected_text,
            {"kind": "species_migration", "species": species, "parameters": {"target_region": projected}},
            0.72,
            "Wniosek modelu o migracji trzeba odróżniać od obserwacji stworzeń.",
            _algorithm_adjustment("sci_migration_language", "migracje o niskim prawdopodobieństwie nazywać presją migracyjną", "SCI poprawiło zbyt pewne twierdzenie o migracji gatunku.", state.get("generation", 0)),
        )
        return VERDICT_REFUTED, 0.2, f"Twierdzenie o migracji gatunku {species} było zbyt pewne.", correction, error, evidence
    return VERDICT_INCONCLUSIVE, 0.38, f"Dane o migracji gatunku {species} są niewystarczające do twardej decyzji.", None, None, evidence


def _verify_species_claim(state, claim, contract=None):
    kind = claim.get("kind")
    species_name = (claim.get("subject") or {}).get("species")
    species = _species_state(state, species_name) or {}
    all_species = [s for s in state.get("species", []) if isinstance(s, dict)]
    fitness = float(species.get("fitness", 1.0))
    history = _species_history(state, species_name)
    evidence = []
    if kind == "species_leader":
        leader = max(all_species, key=lambda s: float(s.get("fitness", 1.0))) if all_species else {}
        is_leader = leader.get("name") == species_name
        evidence.append(_evidence(
            "species_fitness_rank",
            "for" if is_leader else "against",
            "world-state.species",
            f"{species_name} ma fitness {fitness:.2f}; liderem jest {leader.get('name')} ({float(leader.get('fitness', 1.0)):.2f}).",
            0.85,
            {"fitness": fitness, "leader": leader.get("name")},
        ))
        for item in evidence:
            _append_evidence(claim, item)
        if is_leader:
            return VERDICT_SUPPORTED, 0.84, f"{species_name} jest liderem fitness w bieżącym stanie świata.", None, None, evidence
        corrected_text = f"Liderem fitness świata jest {leader.get('name')} ({float(leader.get('fitness', 1.0)):.2f}), a nie {species_name} ({fitness:.2f})."
        correction, error = _make_correction(state, claim, corrected_text, {"kind": "species_leader", "species": leader.get("name")}, 0.9, "Ranking fitness trzeba liczyć z bieżącego stanu, nie z pamięci poprzedniego pokolenia.", None)
        return VERDICT_REFUTED, 0.1, "Twierdzenie o liderze fitness było fałszywe.", correction, error, evidence
    if kind == "species_niche":
        needs = fitness < 0.85
        evidence.append(_evidence(
            "species_niche_fitness",
            "for" if needs else "against",
            "world-state.species",
            f"{species_name} ma fitness {fitness:.2f}; próg ochrony niszy SCI to 0.85.",
            0.7,
            {"fitness": fitness, "history_points": len(history)},
        ))
        for item in evidence:
            _append_evidence(claim, item)
        if needs:
            return VERDICT_SUPPORTED, 0.74, f"{species_name} wymaga ochrony niszy przy fitness {fitness:.2f}.", None, None, evidence
        corrected_text = f"{species_name} nie wymaga pilnej ochrony niszy przy fitness {fitness:.2f}; NEON powinien go obserwować, a nie interweniować rewolucyjnie."
        correction, error = _make_correction(state, claim, corrected_text, {"kind": "species_niche", "species": species_name}, 0.78, "Ochrona niszy ma próg; bez progu NEON nadużywałby interwencji.", None)
        return VERDICT_REFUTED, 0.18, "Twierdzenie o potrzebie ochrony niszy było zbyt mocne.", correction, error, evidence
    # species_fitness
    asserted = (claim.get("parameters") or {}).get("asserted_trend", "up")
    if len(history) >= 2:
        delta = history[-1]["fitness"] - history[0]["fitness"]
        matches = (asserted == "up" and delta > 0.01) or (asserted == "down" and delta < -0.01)
        evidence.append(_evidence(
            "species_fitness_history",
            "for" if matches else "against",
            "Q-BRAIN 4D timeline",
            f"Historia fitness gatunku {species_name}: {history[0]['fitness']:.2f} -> {history[-1]['fitness']:.2f} (delta {delta:+.2f}).",
            0.65,
            {"history": history[-5:], "delta": _round(delta)},
        ))
        for item in evidence:
            _append_evidence(claim, item)
        if matches:
            return VERDICT_SUPPORTED, 0.7, f"Trend fitness gatunku {species_name} jest zgodny z historią Q-BRAIN.", None, None, evidence
        corrected_text = f"Historia Q-BRAIN nie potwierdza trendu {asserted} gatunku {species_name}; delta fitness wynosi {delta:+.2f}."
        correction, error = _make_correction(state, claim, corrected_text, {"kind": "species_fitness", "species": species_name, "parameters": {"asserted_trend": "down" if delta < 0 else "up"}}, 0.74, "Trend wymaga co najmniej dwóch punktów czasu i znaku delty zgodnego z twierdzeniem.", None)
        return VERDICT_REFUTED, 0.2, "Twierdzenie o trendzie fitness było sprzeczne z historią.", correction, error, evidence
    evidence.append(_evidence(
        "species_history_too_short",
        "neutral",
        "Q-BRAIN 4D timeline",
        f"Historia fitness gatunku {species_name} ma tylko {len(history)} punktów; trend jest nierozstrzygnięty.",
        0.25,
        {"history_points": len(history), "fitness": fitness},
    ))
    for item in evidence:
        _append_evidence(claim, item)
    return VERDICT_INCONCLUSIVE, 0.34, "Za mało punktów czasu, by zweryfikować trend fitness.", None, None, evidence


def _verify_player_morality(state, claim, contract=None):
    player = (claim.get("subject") or {}).get("player") or (claim.get("parameters") or {}).get("player")
    record = (state.get("players") or {}).get(player or "", {})
    morality = float(record.get("morality", 0.0)) if isinstance(record, dict) else 0.0
    actual_path = record.get("fate_path") or _fate_path(morality) if isinstance(record, dict) else _fate_path(0.0)
    deed_count = int(record.get("deed_count", 0)) if isinstance(record, dict) else 0
    asserted = (claim.get("parameters") or {}).get("asserted_fate_path") or "Neutral"
    deeds = [d for d in state.get("deed_history", []) if d.get("player") == player]
    matches = asserted == actual_path
    evidence = [
        _evidence(
            "player_morality_record",
            "for" if matches else "against",
            "world-state.players",
            f"NEON zna moralność gracza {player}: {morality:.1f}, ścieżka {actual_path}, czynów: {deed_count}.",
            0.8 if deed_count >= 3 else 0.45,
            {"morality": morality, "fate_path": actual_path, "deed_count": deed_count, "recent_deeds": deeds[-5:]},
        ),
        _evidence(
            "player_reputation_limit",
            "neutral",
            "SCI",
            "NEON zna czyny zapisane w rdzeniu; reputacja NPC i plotka mogą różnić się od prawdy czynów.",
            0.3,
            {"deed_history_count": len(deeds)},
        ),
    ]
    try:
        simulation = qbrain4d.simulate_deed(
            state,
            player=player or "unknown",
            deed=deeds[-1]["deed"] if deeds else "CompletedQuest",
            region=deeds[-1].get("region") if deeds else None,
            generations=5,
            current_morality=morality,
            contract=contract,
        )
        evidence.append(_evidence(
            "qbrain_player_projection",
            "neutral",
            "Q-BRAIN 4D simulate-deed",
            "Q-BRAIN przeliczył konsekwencje ostatniego znanego czynu; projekcja nie zmienia faktu bieżącej moralności.",
            0.3,
            {"recommendation": simulation.get("recommendation"), "risk_delta": simulation.get("risk_delta")},
        ))
    except Exception:
        pass
    for item in evidence:
        _append_evidence(claim, item)
    if matches and deed_count >= 3:
        return VERDICT_SUPPORTED, 0.78, f"Gracz {player} jest {_fate_path_pl(actual_path)} według czynów znanych NEON-owi.", None, None, evidence
    if matches:
        return VERDICT_PARTIALLY_SUPPORTED, 0.52, f"Klasyfikacja gracza {player} zgadza się z moralnością, ale próbka czynów jest mała.", None, None, evidence
    corrected_text = f"Gracz {player} jest {_fate_path_pl(actual_path)} według czynów znanych NEON-owi (moralność {morality:.1f}, czynów: {deed_count}), a nie {_fate_path_pl(asserted)}."
    correction, error = _make_correction(
        state, claim, corrected_text,
        {"kind": "player_morality", "player": player, "parameters": {"asserted_fate_path": actual_path}},
        0.82,
        "Etykietę moralną trzeba wyprowadzać z moralności i progów losu, a nie z wrażenia po jednym czynie.",
        _algorithm_adjustment("sci_player_label_guard", "etykiety czysty/neutralny/winny wymagają moralności, progu i liczby czynów", "SCI poprawiło błędną klasyfikację gracza.", state.get("generation", 0)),
    )
    return VERDICT_REFUTED, 0.16, "Twierdzenie o moralności gracza było sprzeczne z rejestrem czynów.", correction, error, evidence


def _verify_player_karma(state, claim, contract=None):
    """Weryfikacja twierdzenia o karmie gracza (NEON jest karmą)."""
    player = (claim.get("subject") or {}).get("player") or (claim.get("parameters") or {}).get("player")
    karma_state = (state.get("karma") or {}).get("players", {}).get(player or "", {})
    score = float(karma_state.get("karma_score", 0.0)) if isinstance(karma_state, dict) else 0.0
    actual_band = karma_state.get("band", "neutral") if isinstance(karma_state, dict) else "neutral"
    asserted = (claim.get("parameters") or {}).get("asserted_karma_band") or "neutral"
    history = karma_state.get("history", []) if isinstance(karma_state, dict) else []
    pending = karma_state.get("pending_returns", []) if isinstance(karma_state, dict) else []
    matches = asserted == actual_band
    evidence = [
        _evidence(
            "player_karma_record",
            "for" if matches else "against",
            "world-state.karma",
            f"Karma gracza {player}: {score:.1f} ({actual_band}), czynów karmicznych: {len(history)}, "
            f"oczekujących powrotów: {len(pending)}. NEON zna prawdę także bez świadków.",
            0.85 if history else 0.4,
            {"karma_score": score, "karma_band": actual_band, "pending_returns": pending[-3:]},
        ),
        _evidence(
            "karma_vs_morality",
            "neutral",
            "SCI",
            "Karma jest odrębna od moralności/losu: reputacja NPC może różnić się od karmy, bo NPC znają tylko świadków i plotki.",
            0.35,
            {"player": player},
        ),
    ]
    for item in evidence:
        _append_evidence(claim, item)
    if matches and history:
        return VERDICT_SUPPORTED, 0.8, f"Karma gracza {player} jest zgodna z rejestrem NEON-a ({score:.1f}).", None, None, evidence
    if matches:
        return VERDICT_PARTIALLY_SUPPORTED, 0.52, f"Karma gracza {player} zgadza się z rejestrem, ale historia czynów jest pusta.", None, None, evidence
    corrected_text = f"Karma gracza {player} wynosi {score:.1f} ({actual_band}) według rejestru NEON-a, a nie {asserted}."
    correction, error = _make_correction(
        state, claim, corrected_text,
        {"kind": "player_karma", "player": player, "parameters": {"asserted_karma_band": actual_band}},
        0.82,
        "Karmę trzeba wyprowadzać z rejestru czynów i powrotów NEON-a, a nie z reputacji NPC.",
        _algorithm_adjustment("sci_karma_guard", "twierdzenia o karmie wymagają rejestru karmy NEON-a", "SCI poprawiło błędną klasyfikację karmy.", state.get("generation", 0)),
    )
    return VERDICT_REFUTED, 0.16, "Twierdzenie o karmie było sprzeczne z rejestrem NEON-a.", correction, error, evidence


def _verify_evolution_variant(state, claim, contract=None, projection=None):
    parameters = claim.get("parameters") or {}
    variant_index = int(parameters.get("variant_index", 1))
    generation = int(parameters.get("generation", state.get("generation", 0) + 1))
    if projection is None:
        projection = qbrain4d.project_variants(state, generations=5, contract=contract)
    recommended = projection.get("recommended_variant", {})
    recommended_index = int(recommended.get("index", 1))
    variant = next((v for v in projection.get("variants", []) if int(v.get("index", -1)) == variant_index), {})
    recommended_variant = next((v for v in projection.get("variants", []) if int(v.get("index", -1)) == recommended_index), {})
    matches = variant_index == recommended_index and not variant.get("rejected")
    evidence = [
        _evidence(
            "qbrain_variant_projection",
            "for" if matches else "against",
            "Q-BRAIN 4D project",
            (
                f"Q-BRAIN rekomenduje wariant {recommended.get('name')} (wynik {recommended.get('decision_score')}, "
                f"ryzyko {recommended.get('max_risk')}); twierdzenie dotyczy wariantu {VARIANT_NAMES[variant_index]}."
            ),
            0.75,
            {
                "recommended_variant": recommended,
                "variant": {
                    "index": variant.get("index"),
                    "name": variant.get("name"),
                    "decision_score": variant.get("decision_score"),
                    "max_risk": variant.get("max_risk"),
                    "min_fitness": variant.get("min_fitness"),
                    "rejected": variant.get("rejected"),
                    "risks": variant.get("risks", [])[:4],
                },
                "generation": generation,
            },
        ),
        _evidence(
            "qbrain_projection_uncertainty",
            "neutral",
            "Q-BRAIN 4D",
            "Projekcja jest scenariuszem w zmiennej czasu t; niepewność rośnie z horyzontem i decyzjami graczy.",
            0.3,
            {"avg_uncertainty": variant.get("avg_uncertainty"), "horizon_generations": projection.get("horizon_generations")},
        ),
        _qpy_conflict_evidence(state, claim),
    ]
    for item in evidence:
        _append_evidence(claim, item)
    if matches:
        score_gap = float(recommended_variant.get("decision_score", 0.0)) - max(
            [float(v.get("decision_score", -999.0)) for v in projection.get("variants", []) if int(v.get("index", -1)) != recommended_index] or [0.0]
        )
        confidence = _clamp(0.62 + min(0.2, abs(score_gap) * 0.03) - float(recommended_variant.get("avg_uncertainty", 0.2)) * 0.15, 0.5, 0.82)
        return VERDICT_SUPPORTED, confidence, f"Wariant {VARIANT_NAMES[variant_index]} jest najlepszym wyborem według projekcji Q-BRAIN, przy jawnej niepewności modelu.", None, None, evidence
    corrected_text = (
        f"Wariant {recommended.get('name')} jest najlepszym wyborem ewolucji pokolenia {generation} według Q-BRAIN "
        f"(wynik {recommended.get('decision_score')}, ryzyko {recommended.get('max_risk')}); wariant {VARIANT_NAMES[variant_index]} nie powinien zostać wybrany."
    )
    correction, error = _make_correction(
        state, claim, corrected_text,
        {"kind": "evolution_variant", "generation": generation, "parameters": {"variant_index": recommended_index, "generation": generation}},
        0.8,
        "Decyzja ewolucyjna ma wynikać z trajektorii w czasie i ryzyka, a nie z jednorazowego wrażenia o wariancie.",
        _algorithm_adjustment("sci_evolution_projection_guard", "decyzje ewolucyjne wymagają twierdzenia SCI zweryfikowanego projekcją Q-BRAIN", "SCI obaliło twierdzenie o optymalności wariantu ewolucji.", state.get("generation", 0)),
    )
    return VERDICT_REFUTED, 0.18, "Twierdzenie o optymalności wariantu ewolucji było sprzeczne z projekcją Q-BRAIN.", correction, error, evidence


def _verify_emergent_chain(state, claim, contract=None):
    """Weryfikacja twierdzenia o łańcuchu emergentnym na sygnałach świata.

    Łańcuch jest wsparty dowodami, gdy istnieje w aktywnym stanie
    emergencji i jego intensywność przekracza próg podtrzymania; gdy
    łańcucha nie ma albo sygnały go nie podtrzymują, SCI odrzuca
    twierdzenie o emergencji jako nieudowodnione.
    """
    params = claim.get("parameters") or {}
    chain_id = params.get("chain_id") or claim.get("subject")
    em = state.get("emergent") or {}
    chain = next((c for c in em.get("active_chains", []) if c.get("id") == chain_id), None)
    evidence = []
    if chain is None:
        evidence.append(_evidence(
            "emergent_chain_absent", "against", "Emergencja NEON-a",
            f"Łańcuch {chain_id} nie występuje wśród aktywnych łańcuchów emergentnych; "
            "sygnały świata nie podtrzymują twierdzenia o jego emergencji.",
            0.7, {"chain_id": chain_id}))
        correction, error = _make_correction(
            state, claim,
            f"Łańcuch emergentny {chain_id} nie jest aktywny w bieżącym stanie świata; "
            "emergencję można twierdzić tylko przy sygnałach przekraczających próg interakcji.",
            {"kind": "emergent_chain", "chain_id": chain_id, "active": False},
            0.62,
            "Twierdzenie o emergencji wymaga aktywnego łańcucha i mierzalnych przesłanek sygnałowych.",
        )
        for item in evidence:
            _append_evidence(claim, item)
        return VERDICT_REFUTED, 0.24, "Brak aktywnego łańcucha emergentnego — twierdzenie odrzucone.", correction, error, evidence

    intensity = float(chain.get("intensity", 0.0))
    premises = chain.get("premises") or {}
    evidence.append(_evidence(
        "emergent_chain_active", "for", "Emergencja NEON-a",
        f"Łańcuch {chain_id} ({chain.get('name_pl')}) jest aktywny: intensywność {intensity:.2f}, "
        f"systemy {', '.join(chain.get('systems', []))}, przesłanki sygnałowe zapisane przy wyłonieniu.",
        _clamp(0.45 + intensity * 0.45, 0.0, 0.95),
        {"chain_id": chain_id, "intensity": intensity, "premises": premises,
         "scope": chain.get("scope"), "decision_id": chain.get("decision_id")}))
    if intensity >= 0.35:
        verdict, confidence = VERDICT_SUPPORTED, _clamp(0.5 + intensity * 0.35, 0.0, 0.9)
        summary = "Łańcuch emergentny aktywny i podtrzymywany sygnałami świata; emergencja wsparta dowodami."
    else:
        verdict, confidence = VERDICT_PARTIALLY_SUPPORTED, 0.45
        summary = "Łańcuch istnieje, ale intensywność jest poniżej progu wyłonienia; emergencja częściowo wsparta, łańcuch gaśnie."
    for item in evidence:
        _append_evidence(claim, item)
    return verdict, confidence, summary, None, None, evidence


def _verify_metaseed_seed(state, claim, contract=None):
    """Weryfikacja twierdzenia o kandydacie METASeed na danych symulacji seeda.

    Twierdzenie „seed poprawi fitness świata" jest wsparte, gdy kandydat
    istnieje w populacji METASeedów, jego symulowany fitness zgadza się
    z twierdzeniem i przewyższa fitness rdzenia z chwili testu. Kandydat
    nieistniejący, zawyżony fitness albo symulacja gorsza od rdzenia
    oznaczają odrzucenie twierdzenia — selekcja nie może oprzeć się na
    nieudowodnionej poprawie.
    """
    params = claim.get("parameters") or {}
    seed_id = params.get("seed_id") or claim.get("subject")
    seeds = state.get("metaseed_seeds") or {}
    candidate = next((c for c in seeds.get("population", []) if c.get("id") == seed_id), None)
    core = seeds.get("core") or {}
    evidence = []
    if candidate is None and core.get("id") != seed_id:
        evidence.append(_evidence(
            "metaseed_seed_absent", "against", "METASeedy NEON-a",
            f"Kandydat {seed_id} nie występuje w populacji METASeedów ani jako rdzeń; "
            "twierdzenie o jego poprawie fitness nie ma danych symulacyjnych.",
            0.75, {"seed_id": seed_id}))
        correction, error = _make_correction(
            state, claim,
            f"METASeed {seed_id} nie istnieje w populacji seedów; poprawę fitness świata "
            "można twierdzić tylko dla kandydata przetestowanego symulacją Q-BRAIN.",
            {"kind": "metaseed_seed", "seed_id": seed_id, "exists": False},
            0.65,
            "Twierdzenie o seedzie wymaga istniejącego kandydata i zapisanej symulacji.",
        )
        for item in evidence:
            _append_evidence(claim, item)
        return VERDICT_REFUTED, 0.22, "Brak kandydata METASeed — twierdzenie odrzucone.", correction, error, evidence

    simulated = float((candidate or {}).get("simulated_fitness", core.get("fitness") or 0.0))
    core_fitness = params.get("core_fitness")
    if core_fitness is None:
        core_fitness = (candidate or {}).get("core_fitness_at_test", core.get("fitness") or 0.0)
    core_fitness = float(core_fitness or 0.0)
    claimed = params.get("claimed_fitness")
    claimed = float(claimed) if claimed is not None else simulated
    components = (candidate or {}).get("simulated_components") or {}
    evidence.append(_evidence(
        "metaseed_seed_simulation", "for", "METASeedy NEON-a (symulacja Q-BRAIN)",
        f"Kandydat {seed_id}: symulowany fitness {simulated:.3f} wobec rdzenia "
        f"{core_fitness:.3f} (różnorodność {components.get('diversity')}, "
        f"stabilność {components.get('stability')}, trafność predykcji "
        f"{components.get('prediction_accuracy')}).",
        _clamp(0.45 + abs(simulated - core_fitness) * 1.5, 0.0, 0.9),
        {"seed_id": seed_id, "simulated_fitness": simulated,
         "core_fitness": core_fitness, "components": components}))
    if abs(claimed - simulated) > 0.05:
        evidence.append(_evidence(
            "metaseed_seed_claim_mismatch", "against", "METASeedy NEON-a",
            f"Twierdzony fitness {claimed:.3f} różni się od symulowanego {simulated:.3f} "
            "o więcej niż 0,05 — twierdzenie zawyża wynik symulacji.",
            0.7, {"claimed_fitness": claimed, "simulated_fitness": simulated}))
        correction, error = _make_correction(
            state, claim,
            f"METASeed {seed_id} ma symulowany fitness {simulated:.3f}, nie {claimed:.3f}; "
            "selekcja może używać wyłącznie wyniku symulacji.",
            {"kind": "metaseed_seed", "seed_id": seed_id, "claimed_fitness": simulated},
            0.68,
            "Twierdzenie o fitness seeda musi zgadzać się z zapisaną symulacją.",
        )
        for item in evidence:
            _append_evidence(claim, item)
        return VERDICT_REFUTED, 0.28, "Zawyżony fitness kandydata — twierdzenie odrzucone.", correction, error, evidence

    if simulated > core_fitness + 0.005:
        verdict, confidence = VERDICT_SUPPORTED, _clamp(0.55 + (simulated - core_fitness) * 1.2, 0.0, 0.9)
        summary = "Symulacja Q-BRAIN wspiera poprawę fitness świata przez kandydata METASeed."
    elif simulated >= core_fitness - 0.02:
        verdict, confidence = VERDICT_PARTIALLY_SUPPORTED, 0.45
        summary = ("Kandydat jest porównywalny z rdzeniem; poprawa fitness nie jest "
                   "udowodniona ponad margines selekcji.")
    else:
        correction, error = _make_correction(
            state, claim,
            f"METASeed {seed_id} ma symulowany fitness {simulated:.3f}, niższy od rdzenia "
            f"{core_fitness:.3f}; selekcja tego kandydata pogorszyłaby świat.",
            {"kind": "metaseed_seed", "seed_id": seed_id, "improves_world": False},
            0.66,
            "Kandydat gorszy od rdzenia nie może wygrać selekcji na podstawie twierdzenia o poprawie.",
        )
        for item in evidence:
            _append_evidence(claim, item)
        return VERDICT_REFUTED, 0.3, "Kandydat gorszy od rdzenia — twierdzenie odrzucone.", correction, error, evidence
    for item in evidence:
        _append_evidence(claim, item)
    return verdict, confidence, summary, None, None, evidence


def _verify_generic(state, claim, contract=None):
    evidence = [
        _evidence(
            "generic_no_verifier",
            "neutral",
            "SCI",
            "Twierdzenie ogólne nie ma mierzalnego predykatu ani znanego weryfikatora; SCI nie może uczciwie potwierdzić go danymi świata.",
            0.2,
            {"kind": claim.get("kind"), "predicate": claim.get("predicate")},
        ),
        _qpy_conflict_evidence(state, claim),
    ]
    for item in evidence:
        _append_evidence(claim, item)
    return VERDICT_INCONCLUSIVE, 0.3, "Twierdzenie wymaga doprecyzowania podmiotu, zakresu i miary, zanim NEON użyje go do decyzji.", None, None, evidence


def verify_claim(state, claim_id=None, payload=None, contract=None, projection=None, critique_first=True):
    """Weryfikator SCI: dowody świata, Q-BRAIN i QPY aktualizują pewność twierdzenia."""
    ensure_sci_state(state, contract=contract)
    if not claim_id and payload:
        added = add_claim(state, payload, contract=contract)
        if not added.get("ok"):
            return added
        claim_id = added["claim"]["id"]
    claim = _find_claim(state, claim_id=claim_id)
    if not claim:
        return {"ok": False, "error": f"Nie znaleziono twierdzenia: {claim_id}"}
    critique_result = None
    if critique_first and claim.get("status") == STATUS_HYPOTHESIS:
        critique_result = critique_claim(state, claim_id=claim_id, contract=contract)
        claim = _find_claim(state, claim_id=claim_id)
    kind = claim.get("kind")
    if kind == "region_safety":
        verdict, confidence, summary, correction, error, evidence = _verify_region_safety(state, claim, contract=contract)
    elif kind == "region_danger":
        verdict, confidence, summary, correction, error, evidence = _verify_region_danger(state, claim, contract=contract)
    elif kind == "species_migration":
        verdict, confidence, summary, correction, error, evidence = _verify_species_migration(state, claim, contract=contract)
    elif kind in ("species_leader", "species_niche", "species_fitness"):
        verdict, confidence, summary, correction, error, evidence = _verify_species_claim(state, claim, contract=contract)
    elif kind == "player_karma":
        verdict, confidence, summary, correction, error, evidence = _verify_player_karma(state, claim, contract=contract)
    elif kind == "player_morality":
        verdict, confidence, summary, correction, error, evidence = _verify_player_morality(state, claim, contract=contract)
    elif kind == "evolution_variant":
        verdict, confidence, summary, correction, error, evidence = _verify_evolution_variant(state, claim, contract=contract, projection=projection)
    elif kind == "emergent_chain":
        verdict, confidence, summary, correction, error, evidence = _verify_emergent_chain(state, claim, contract=contract)
    elif kind == "metaseed_seed":
        verdict, confidence, summary, correction, error, evidence = _verify_metaseed_seed(state, claim, contract=contract)
    else:
        verdict, confidence, summary, correction, error, evidence = _verify_generic(state, claim, contract=contract)

    balance = _evidence_balance(claim)
    evidence_strength = _round(_clamp(max(balance["strength"], max([float(e.get("strength", 0.0)) for e in evidence] or [0.0])), 0.0, 1.0))
    claim["confidence"] = _round(_clamp(confidence, 0.05, 0.95))
    if verdict in (VERDICT_SUPPORTED, VERDICT_PARTIALLY_SUPPORTED):
        claim["status"] = STATUS_VERIFIED
    elif verdict == VERDICT_REFUTED:
        claim["status"] = STATUS_CORRECTED if correction else STATUS_REJECTED
    else:
        claim["status"] = STATUS_CRITICIZED
    claim["verification"] = {
        "verdict": verdict,
        "method": "sci_evidence_verification",
        "checked_at": _now_iso(),
        "summary": summary,
        "evidence_strength": evidence_strength,
        "evidence_balance": balance,
        "evidence_summary": [e.get("description") for e in evidence],
        "qbrain_used": any("Q-BRAIN" in str(e.get("source", "")) for e in evidence),
        "qpy_used": any("QPY" in str(e.get("source", "")) for e in evidence),
    }
    if error and not error.get("evidence"):
        error["evidence"] = claim["verification"]["evidence_summary"]
    if verdict == VERDICT_REFUTED:
        sentence = (
            f"Samokrytyka: myliłem się w twierdzeniu „{claim['text']}”; dowody zmuszają mnie do poprawki: "
            f"{(correction or {}).get('text', summary)}"
        )
    elif verdict == VERDICT_INCONCLUSIVE:
        sentence = (
            f"Samokrytyka: nie mam dość dowodów, by zamienić twierdzenie „{claim['text']}” w decyzję; "
            "pozostaje hipotezą z jawnie oznaczoną niepewnością."
        )
    else:
        sentence = (
            f"Samokrytyka: twierdzenie „{claim['text']}” przetrwało krytykę i weryfikację, "
            f"ale jego pewność ograniczam do {claim['confidence']:.2f}, bo dowody świata i projekcje mają granice."
        )
    claim["self_criticism_sentence"] = sentence
    state["sci"]["last_self_criticism"] = sentence
    _history(claim, "claim_verified", {"verdict": verdict, "confidence": claim["confidence"]})
    _refresh_decision_use(claim)
    cycle = {
        "claim_id": claim["id"],
        "verdict": verdict,
        "status": claim["status"],
        "confidence": claim["confidence"],
        "corrected_claim_id": claim.get("corrected_claim_id"),
        "error_id": error.get("id") if error else None,
        "self_criticism_sentence": sentence,
        "timestamp": _now_iso(),
        "generation": int(state.get("generation", 0)),
    }
    state["sci"]["last_cycle"] = copy.deepcopy(cycle)
    state["sci"].setdefault("cycle_log", []).append(cycle)
    state["sci"]["cycle_log"] = state["sci"]["cycle_log"][-CYCLE_LOG_MAX:]
    return {
        "ok": True,
        "claim": copy.deepcopy(claim),
        "critique": critique_result,
        "verification": copy.deepcopy(claim["verification"]),
        "corrected_claim": copy.deepcopy(correction) if correction else None,
        "error_log_entry": copy.deepcopy(error) if error else None,
        "self_criticism_sentence": sentence,
        "decision_use": copy.deepcopy(claim["decision_use"]),
    }


def _run_metaseed_batch(state, conclusions, plan=None, contract=None):
    """Zgodność z METASeed: refleksja nad wnioskami rozumowania i planem."""
    ensure_sci_state(state, contract=contract)
    plan = plan if isinstance(plan, dict) else {}
    records = []
    results = []

    def payload_from_conclusion(conclusion):
        if not isinstance(conclusion, dict):
            return {"text": _clean_text(conclusion), "source": "METASeed reflection"}
        text = _clean_text(conclusion.get("claim") or conclusion.get("text"))
        subject = conclusion.get("subject")
        basis = conclusion.get("basis") if isinstance(conclusion.get("basis"), dict) else {}
        payload = {
            "text": text,
            "source": "METASeed reflection",
            "confidence": conclusion.get("confidence", 0.5),
            "parameters": {},
        }
        region = normalize_region(subject) or normalize_region(basis.get("region")) or _region_from_text(text)
        if region:
            payload["region"] = region
        species = _species_from_text(state, text)
        if species:
            payload["species"] = species
        folded = _fold(text)
        known_players = state.get("players") if isinstance(state.get("players"), dict) else {}
        morality_context = any(word in folded for word in ("gracz", "czysty", "winny", "neutralny", "los w strone"))
        if subject and not region and not species and (str(subject) in known_players or morality_context):
            payload["player"] = str(subject)
        danger_phrases = (
            "niebezpiecz", "zagro", "ryzyk", "wysoka aktywnosc sejsmiczna",
            "silny wstrzas", "wymagaja wzmocnien", "wstrzas jest mozliwy")
        if "los w strone: winny" in folded:
            payload["kind"] = "player_morality"
            payload["parameters"]["asserted_fate_path"] = "Guilty"
        elif "los w strone: czysty" in folded:
            payload["kind"] = "player_morality"
            payload["parameters"]["asserted_fate_path"] = "Pure"
        elif region and any(phrase in folded for phrase in danger_phrases):
            payload["kind"] = "region_danger"
        elif "bezpiecz" in folded and region:
            payload["kind"] = "region_safety"
        return payload

    def record_from_cycle(conclusion, cycle):
        claim = cycle.get("claim") or {}
        corrected = cycle.get("corrected_claim") or {}
        status = claim.get("status")
        verdict = (claim.get("verification") or {}).get("verdict")
        if status == STATUS_VERIFIED:
            record_status = "verified"
        elif status in (STATUS_CORRECTED, STATUS_REJECTED):
            record_status = "corrected"
        else:
            record_status = "hypothesis"
        return {
            "claim": claim.get("text") or (conclusion.get("claim") if isinstance(conclusion, dict) else str(conclusion)),
            "subject": conclusion.get("subject") if isinstance(conclusion, dict) else None,
            "basis": copy.deepcopy(conclusion.get("basis") or {}) if isinstance(conclusion, dict) else {},
            "confidence": conclusion.get("confidence", 0.5) if isinstance(conclusion, dict) else 0.5,
            "confidence_after": claim.get("confidence"),
            "status": record_status,
            "sci_status": status,
            "verdict": verdict,
            "critiques": [c.get("text") for c in (cycle.get("critique") or {}).get("critiques", [])],
            "evidence_for": [e.get("description") for e in claim.get("evidence_for", [])],
            "evidence_against": [e.get("description") for e in claim.get("evidence_against", [])],
            "corrected_claim": corrected.get("text"),
            "sci_claim_id": claim.get("id"),
            "corrected_claim_id": claim.get("corrected_claim_id"),
            "self_criticism_sentence": cycle.get("self_criticism_sentence"),
        }

    for conclusion in conclusions or []:
        payload = payload_from_conclusion(conclusion)
        if not payload.get("text"):
            continue
        cycle = run_sci_cycle(state, payload=payload, contract=contract)
        results.append(cycle)
        records.append(record_from_cycle(conclusion, cycle))

    variant_index = plan.get("evolution_variant_index")
    if variant_index is not None:
        try:
            variant_index = int(variant_index)
        except (TypeError, ValueError):
            variant_index = None
    if variant_index is not None and 0 <= variant_index <= 2:
        generation = int(plan.get("generation", state.get("generation", 0)) + 1)
        cycle = run_sci_cycle(
            state,
            payload={
                "text": f"Wariant {VARIANT_NAMES[variant_index]} jest najlepszym wyborem ewolucji pokolenia {generation}.",
                "kind": "evolution_variant",
                "generation": generation,
                "source": "METASeed plan reflection",
                "parameters": {"variant_index": variant_index, "generation": generation},
            },
            contract=contract,
        )
        results.append(cycle)
        records.append(record_from_cycle({"claim": cycle.get("claim", {}).get("text"), "subject": "evolution", "basis": {}, "confidence": 0.5}, cycle))

    verified = sum(1 for record in records if record["status"] == "verified")
    corrected = sum(1 for record in records if record["status"] == "corrected")
    hypotheses = sum(1 for record in records if record["status"] == "hypothesis")
    sentence = (
        f"Samokrytyka SCI: zweryfikowałem {verified} twierdzeń METASeed, poprawiłem {corrected}, "
        f"a {hypotheses} zostawiłem jako hipotezy, bo dowody świata nie uzasadniały pewności."
    )
    state["sci"]["last_self_criticism"] = sentence
    return {
        "ok": True,
        "engine": "sci",
        "claims": records,
        "verified": verified,
        "corrected": corrected,
        "hypotheses": hypotheses,
        "self_criticism_sentence": sentence,
        "self_critique_sentence": sentence,
        "plan": copy.deepcopy(plan),
        "results": results,
    }


def run_sci_cycle(state, claim_id=None, payload=None, contract=None, projection=None):
    """Pełny cykl SCI: twierdzenie -> krytyka -> weryfikacja -> poprawka.

    Zgodność METASeed: run_sci_cycle(state, conclusions, plan) wykonuje
    refleksję wsadową nad wnioskami rozumowania i planem poznawczym.
    """
    if isinstance(claim_id, (list, tuple)):
        return _run_metaseed_batch(state, list(claim_id), plan=payload, contract=contract)
    ensure_sci_state(state, contract=contract)
    if not claim_id:
        added = add_claim(state, payload or {}, contract=contract)
        if not added.get("ok"):
            return added
        claim_id = added["claim"]["id"]
    critique = critique_claim(state, claim_id=claim_id, contract=contract)
    verification = verify_claim(state, claim_id=claim_id, contract=contract, projection=projection, critique_first=False)
    return {
        "ok": True,
        "cycle": ["generowanie twierdzeń", "krytykowanie twierdzeń", "weryfikacja dowodów", "poprawianie błędów"],
        "critique": critique,
        "verification": verification,
        "claim": verification.get("claim"),
        "corrected_claim": verification.get("corrected_claim"),
        "error_log_entry": verification.get("error_log_entry"),
        "self_criticism_sentence": verification.get("self_criticism_sentence"),
    }


def evaluate_evolution_decision(state, projection, variants, chosen_index, generation, contract=None):
    """SCI dla decyzji ewolucyjnej: każde twierdzenie o wariancie przechodzi cykl."""
    ensure_sci_state(state, contract=contract)
    results = []
    chosen_claim = None
    corrections = 0
    errors_before = len(state["sci"].get("error_log", []))
    for variant in variants:
        index = int(variant.get("index", 0))
        added = add_claim(
            state,
            {
                "text": f"Wariant {VARIANT_NAMES[index]} jest najlepszym wyborem ewolucji pokolenia {generation}.",
                "kind": "evolution_variant",
                "generation": generation,
                "source": "NEON evolution SCI",
                "confidence": 0.5,
                "parameters": {"variant_index": index, "generation": generation},
            },
            contract=contract,
            source_default="NEON evolution SCI",
        )
        claim_id = added.get("claim", {}).get("id")
        if not claim_id:
            continue
        cycle = run_sci_cycle(state, claim_id=claim_id, contract=contract, projection=projection)
        claim = cycle.get("claim") or {}
        if index == int(chosen_index):
            chosen_claim = claim
        if cycle.get("corrected_claim"):
            corrections += 1
        results.append({
            "variant_index": index,
            "variant_name": VARIANT_NAMES[index],
            "claim_id": claim_id,
            "status": claim.get("status"),
            "confidence": claim.get("confidence"),
            "verdict": (claim.get("verification") or {}).get("verdict"),
            "decision_use": claim.get("decision_use"),
            "self_criticism_sentence": cycle.get("self_criticism_sentence"),
        })
    legacy_best = None
    if variants:
        legacy_best = max(variants, key=lambda v: float(v.get("legacy_one_step_score", -999.0))).get("index")
    adjustment = None
    if legacy_best is not None and int(legacy_best) != int(chosen_index):
        adjustment = _algorithm_adjustment(
            "sci_legacy_score_guard",
            "jednokrokowy scoring nie może nadpisywać projekcji Q-BRAIN zweryfikowanej przez SCI",
            f"Jednokrokowy scoring wskazywał wariant {VARIANT_NAMES[int(legacy_best)]}, ale projekcja Q-BRAIN i SCI wybrały wariant {VARIANT_NAMES[int(chosen_index)]}.",
            generation,
        )
        state.setdefault("algorithm_adjustments", []).append(copy.deepcopy(adjustment))
    chosen_sentence = (chosen_claim or {}).get("self_criticism_sentence") or (
        f"Samokrytyka: wybrałem wariant {VARIANT_NAMES[int(chosen_index)]} na podstawie projekcji Q-BRAIN, "
        "nie pewności; ryzyko i niepewność pozostają jawne."
    )
    state["sci"]["last_self_criticism"] = chosen_sentence
    summary = {
        "generation": int(generation),
        "chosen_variant_index": int(chosen_index),
        "chosen_variant": VARIANT_NAMES[int(chosen_index)],
        "chosen_claim_id": (chosen_claim or {}).get("id"),
        "chosen_claim_status": (chosen_claim or {}).get("status"),
        "chosen_confidence": (chosen_claim or {}).get("confidence"),
        "claims_evaluated": len(results),
        "corrections": corrections,
        "new_error_log_entries": len(state["sci"].get("error_log", [])) - errors_before,
        "legacy_best_index": legacy_best,
        "algorithm_adjustment": adjustment,
        "self_criticism_sentence": chosen_sentence,
        "results": results,
    }
    state["sci"]["last_cycle"] = {
        "kind": "evolution_decision",
        "generation": int(generation),
        "chosen_claim_id": summary["chosen_claim_id"],
        "self_criticism_sentence": chosen_sentence,
        "timestamp": _now_iso(),
    }
    return summary


def claims_view(state, status=None, kind=None, limit=80, contract=None, generate=True):
    ensure_sci_state(state, contract=contract)
    if generate:
        generate_claims(state, contract=contract, limit=80)
    claims = [c for c in state["sci"].get("claims", []) if isinstance(c, dict)]
    if status:
        status_code = STATUS_FROM_PL.get(str(status).lower(), str(status))
        claims = [c for c in claims if c.get("status") == status_code]
    if kind:
        claims = [c for c in claims if c.get("kind") == kind]
    try:
        limit = int(limit)
    except (TypeError, ValueError):
        limit = 80
    limit = int(_clamp(limit, 1, CLAIMS_MAX))
    counts = {code: 0 for code in STATUS_PL}
    for claim in state["sci"].get("claims", []):
        if claim.get("status") in counts:
            counts[claim["status"]] += 1
    return {
        "ok": True,
        "name": SCI_NAME,
        "version": SCI_VERSION,
        "definition": SCI_DEFINITION,
        "generation": state.get("generation"),
        "claim_count": len(state["sci"].get("claims", [])),
        "returned_count": min(len(claims), limit),
        "counts_by_status": counts,
        "counts_by_status_pl": {STATUS_PL[k]: v for k, v in counts.items()},
        "last_self_criticism": state["sci"].get("last_self_criticism"),
        "claims": copy.deepcopy(claims[-limit:]),
    }


def errors_view(state, limit=80, contract=None):
    ensure_sci_state(state, contract=contract)
    try:
        limit = int(limit)
    except (TypeError, ValueError):
        limit = 80
    limit = int(_clamp(limit, 1, ERRORS_MAX))
    errors = state["sci"].get("error_log", [])
    return {
        "ok": True,
        "name": SCI_NAME,
        "version": SCI_VERSION,
        "definition": SCI_DEFINITION,
        "generation": state.get("generation"),
        "error_count": len(errors),
        "returned_count": min(len(errors), limit),
        "errors": copy.deepcopy(errors[-limit:]),
        "last_self_criticism": state["sci"].get("last_self_criticism"),
    }


def sci_summary(state, contract=None):
    ensure_sci_state(state, contract=contract)
    claims = state["sci"].get("claims", [])
    counts = {code: 0 for code in STATUS_PL}
    for claim in claims:
        if claim.get("status") in counts:
            counts[claim["status"]] += 1
    return {
        "name": SCI_NAME,
        "version": SCI_VERSION,
        "definition": SCI_DEFINITION,
        "claim_count": len(claims),
        "counts_by_status": counts,
        "counts_by_status_pl": {STATUS_PL[k]: v for k, v in counts.items()},
        "error_count": len(state["sci"].get("error_log", [])),
        "last_self_criticism": state["sci"].get("last_self_criticism"),
        "last_cycle": copy.deepcopy(state["sci"].get("last_cycle")),
        "endpoints": [
            "GET /sci/claims",
            "POST /sci/claim",
            "POST /sci/critique",
            "POST /sci/verify",
            "POST /sci/cycle",
            "GET /sci/errors",
        ],
    }


def sci_status_text(state, contract=None):
    summary = sci_summary(state, contract=contract)
    claims = state["sci"].get("claims", [])
    recent = claims[-1] if claims else None
    recent_text = "brak twierdzeń"
    if recent:
        recent_text = (
            f"ostatnie twierdzenie: „{recent.get('text')}” "
            f"({recent.get('status_pl')}, pewność {float(recent.get('confidence', 0.0)):.2f})"
        )
    errors = state["sci"].get("error_log", [])
    error_text = "dziennik błędów jest pusty"
    if errors:
        last = errors[-1]
        error_text = f"ostatnia lekcja: {last.get('lesson')}"
    return (
        f"Self-Critical Intelligence działa w pokoleniu {state.get('generation')}: "
        f"{summary['claim_count']} twierdzeń, {summary['error_count']} wpisów w dzienniku błędów. "
        f"{recent_text}. {error_text}. "
        f"{summary.get('last_self_criticism') or 'Samokrytyka: NEON będzie oznaczał niepewność, zamiast ukrywać ją za pewnością.'}"
    )
