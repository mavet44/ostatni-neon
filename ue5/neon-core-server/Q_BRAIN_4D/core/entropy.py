#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Entropia NEON-a: logika emergencji sterowana równowagą porządku i chaosu.

Zasada Wiktora (2026-12-13): system oparty na logiczności emergencji
i entropii — naturalnej (natura/kosmos) oraz sztucznej, kontrolowanej
przez NEON-a. Ten moduł mierzy entropię jako wielkość obliczeniową gry:

- **entropia naturalna świata** — nieporządek wynikający ze stanu świata:
  rozproszenie pól regionów, niepewność pogody, presja sejsmiczno-
  zniszczeniowa, różnorodność/dyspersja gatunków i chaos zdarzeń
  (w tym rozkład ciał, gdy stan gry go zawiera);
- **entropia poznawcza Q-BRAIN** — rozkład aktywacji neuronów kuli,
  różnorodność łańcuchów emergentnych i niepewność predykcji;
- **entropia sztuczna NEON-a** — kontrolowane wstrzykiwanie nowości
  (eksploracja wariantów, kandydaci emergentni, temperatura scenariuszy)
  z budżetem entropii. Jest deterministycznie wyprowadzana ze stanu
  i pokolenia, więc testy są odtwarzalne.

Sterownik utrzymuje dynamiczną równowagę jak w naturze: zbyt niska
entropia oznacza świat zastygły — NEON zwiększa sztuczną entropię
(nowe warianty i zdarzenia); zbyt wysoka oznacza chaos — NEON obniża
entropię (porządkowanie, reguły stabilizujące, szybsze wygaszanie
łańcuchów). Entropia jest sygnałem ewaluacji emergentnej i predykcji
Q-BRAIN, a decyzje o budżecie trafiają do księgi odpowiedzialności.

Uczciwa granica: entropia jest tu modelem obliczeniowym gry
inspirowanym naturą i kosmosem (rozkład, nieporządek, termodynamika
jako inspiracja), nie fizyką ani twierdzeniem o entropii Wszechświata.
"""

from __future__ import annotations

import copy
import hashlib
import math

from .coordinate_system import (
    ENTROPY_STATUS,
    clamp_value as _clamp,
    merge_contract as _contract,
    now_iso as _now_iso,
    round_value as _round,
)
from .state_engine import calculate_metrics

ENTROPY_MODEL = "Entropia NEON-a"
ENTROPY_VERSION = 1
TARGET_ENTROPY = 0.5
TARGET_BAND = (0.35, 0.65)
LOW_ENTROPY_THRESHOLD = TARGET_BAND[0]
HIGH_ENTROPY_THRESHOLD = TARGET_BAND[1]
DEFAULT_ARTIFICIAL_BUDGET = 0.5
ENTROPY_HISTORY_MAX = 120


# ---------------------------------------------------------------------------
# Miary entropii (Shannon, normalizacja 0..1)
# ---------------------------------------------------------------------------

def shannon_entropy(probabilities, normalized=True):
    """Entropia Shannona rozkładu; przy normalizacji zwraca 0..1."""
    probs = [float(p) for p in probabilities if float(p) > 0]
    if not probs:
        return 0.0
    total = sum(probs)
    if total <= 0:
        return 0.0
    probs = [p / total for p in probs]
    entropy = -sum(p * math.log2(p) for p in probs)
    if normalized:
        max_entropy = math.log2(len(probs)) if len(probs) > 1 else 1.0
        return _round(_clamp(entropy / max_entropy, 0.0, 1.0)) if max_entropy else 0.0
    return _round(entropy)


def categorical_entropy(labels, categories=None):
    """Entropia różnorodności kategorii (np. reguł łańcuchów emergentnych)."""
    labels = [str(x) for x in labels if x is not None]
    if not labels:
        return 0.0
    counts = {}
    for label in labels:
        counts[label] = counts.get(label, 0) + 1
    total_categories = int(categories) if categories else max(2, len(counts))
    probs = [count / len(labels) for count in counts.values()]
    entropy = -sum(p * math.log2(p) for p in probs)
    max_entropy = math.log2(max(2, total_categories))
    return _round(_clamp(entropy / max_entropy, 0.0, 1.0))


def numeric_distribution_entropy(values, bins=8):
    """Entropia histogramu wartości liczbowych (rozproszenie rozkładu)."""
    vals = [float(v) for v in values if v is not None]
    if len(vals) < 2:
        return 0.0
    low, high = min(vals), max(vals)
    if high <= low:
        return 0.0
    bins = max(2, int(bins))
    counts = [0] * bins
    for value in vals:
        index = int((value - low) / (high - low) * bins)
        counts[min(bins - 1, index)] += 1
    return shannon_entropy(counts)


def _level_histogram_entropy(values, max_level=10):
    counts = [0] * (int(max_level) + 1)
    for value in values:
        counts[int(_clamp(int(value), 0, max_level))] += 1
    return shannon_entropy(counts)


def _dispersion(values):
    vals = [float(v) for v in values if v is not None]
    if len(vals) < 2:
        return 0.0
    mean = sum(vals) / len(vals)
    variance = sum((v - mean) ** 2 for v in vals) / len(vals)
    return _round(_clamp(math.sqrt(variance) / 3.0, 0.0, 1.0))


def activation_entropy(activations):
    """Entropia rozkładu aktywacji neuronów kuli (dict/list/Network summary)."""
    if activations is None:
        return 0.0
    if isinstance(activations, dict):
        values = []
        for value in activations.values():
            if isinstance(value, dict):
                values.append(value.get("activation", value.get("value", 0.0)))
            else:
                values.append(value)
    elif isinstance(activations, (list, tuple)):
        values = [v.get("activation", 0.0) if isinstance(v, dict) else v for v in activations]
    else:
        values = []
    values = [_clamp(float(v), 0.0, 1.0) for v in values if v is not None]
    if not values:
        return 0.0
    # Entropia aktywacji łączy rozkład energii sieci i rozproszenie poziomów:
    # sieć zastygła (wszystkie neurony równe) ma niską entropię, sieć
    # zróżnicowana i aktywna — wysoką.
    energy_entropy = shannon_entropy([v + 0.02 for v in values])
    spread = numeric_distribution_entropy(values, bins=8)
    return _round(_clamp(0.55 * energy_entropy + 0.45 * spread, 0.0, 1.0))


def _proxy_activations(state):
    """Proxy aktywacji z pól regionów i fitness, gdy sieć nie jest podana."""
    values = []
    for region in state.get("regions", []):
        values.append(_clamp((int(region.get("neon_level", 0)) + int(region.get("magic_level", 0))) / 20.0, 0.0, 1.0))
        values.append(_clamp(int(region.get("danger", 0)) / 10.0, 0.0, 1.0))
        values.append(_clamp(int(region.get("vegetation", 0)) / 10.0, 0.0, 1.0))
        values.append(_clamp(int(region.get("seismic_activity", 0)) / 10.0, 0.0, 1.0))
    for species in state.get("species", []):
        values.append(_clamp((float(species.get("fitness", 1.0)) - 0.4) / 1.0, 0.0, 1.0))
    return values


def prediction_uncertainty_entropy(projection=None, forecast=None):
    """Entropia niepewności predykcji: scenariusze + średnia niepewność."""
    parts = []
    weights = []
    if projection:
        probs = [p.get("probability", 0.0) for p in projection.get("scenario_probabilities", [])]
        if probs:
            parts.append(shannon_entropy(probs))
            weights.append(0.6)
        uncertainties = [v.get("avg_uncertainty", 0.0) for v in projection.get("variants", [])]
        if uncertainties:
            parts.append(_clamp(sum(float(u) for u in uncertainties) / len(uncertainties) / 0.6, 0.0, 1.0))
            weights.append(0.4)
    if forecast:
        weather_probs = (forecast.get("weather") or {}).get("probabilities") or {}
        if weather_probs:
            parts.append(shannon_entropy(list(weather_probs.values())))
            weights.append(0.35)
        uncertainty = (forecast.get("uncertainty") or {}).get("avg_projection_uncertainty")
        if uncertainty is not None:
            parts.append(_clamp(float(uncertainty) / 0.6, 0.0, 1.0))
            weights.append(0.25)
    if not parts:
        return 0.35  # neutralny prior: brak predykcji nie znaczy zerowej niepewności
    total_weight = sum(weights) or 1.0
    return _round(_clamp(sum(p * w for p, w in zip(parts, weights)) / total_weight, 0.0, 1.0))


def emergent_diversity_entropy(state, signals=None):
    """Różnorodność łańcuchów emergentnych i kandydatów (reguły/systemy/zakresy)."""
    emergent = state.get("emergent") if isinstance(state.get("emergent"), dict) else {}
    chains = [c for c in emergent.get("active_chains", []) if isinstance(c, dict)]
    if not chains:
        # Brak łańcuchów: różnorodność emergentna jest niska, ale sygnały
        # świata mogą wskazywać potencjał wyłonienia (mierzony osobno).
        potential = 0.0
        if isinstance(signals, dict):
            weather = signals.get("weather") or {}
            potential = _clamp(
                float(weather.get("neon_storm", 0.0)) * 0.3
                + float((signals.get("rumor") or {}).get("rumor_strength", 0.0)) * 0.3
                + (0.25 if (signals.get("seismic") or {}).get("recent_quake") else 0.0),
                0.0, 0.45)
        return {"entropy": _round(potential), "active_chains": 0, "distinct_rules": 0,
                "distinct_systems": 0, "basis": "brak aktywnych łańcuchów; potencjał z sygnałów"}
    rule_entropy = categorical_entropy([c.get("rule_id") for c in chains], categories=10)
    systems = []
    for chain in chains:
        systems.extend(chain.get("systems") or [])
    system_entropy = categorical_entropy(systems, categories=12)
    scopes = []
    for chain in chains:
        scope = chain.get("scope") or {}
        scopes.append(scope.get("region") or scope.get("island") or scope.get("player") or "world")
    scope_entropy = categorical_entropy(scopes, categories=max(4, len(state.get("regions", [])) or 4))
    intensity_spread = numeric_distribution_entropy([c.get("intensity", 0.0) for c in chains], bins=6)
    entropy = _clamp(0.4 * rule_entropy + 0.3 * system_entropy + 0.2 * scope_entropy + 0.1 * intensity_spread, 0.0, 1.0)
    return {
        "entropy": _round(entropy),
        "active_chains": len(chains),
        "distinct_rules": len({c.get("rule_id") for c in chains}),
        "distinct_systems": len(set(systems)),
        "rule_entropy": rule_entropy,
        "system_entropy": system_entropy,
        "scope_entropy": scope_entropy,
        "basis": "rozkład reguł, systemów i zakresów aktywnych łańcuchów",
    }


def _corpse_decay_entropy(state):
    """Entropia rozkładu ciał, gdy stan gry zawiera ciała/zwłoki (opcjonalnie)."""
    corpses = []
    for key in ("corpses", "dead_bodies", "bodies", "corpse_decay"):
        value = state.get(key)
        if isinstance(value, list):
            corpses.extend([c for c in value if isinstance(c, dict)])
        elif isinstance(value, dict):
            corpses.extend([c for c in value.values() if isinstance(c, dict)])
    if not corpses:
        return {"entropy": 0.0, "count": 0, "available": False}
    stages = []
    for corpse in corpses:
        stage = corpse.get("decay_stage", corpse.get("stage", corpse.get("decomposition", 0)))
        try:
            stages.append(float(stage))
        except (TypeError, ValueError):
            stages.append(0.0)
    return {"entropy": numeric_distribution_entropy(stages, bins=6), "count": len(corpses), "available": True}


def natural_entropy(state, forecast=None, signals=None, metrics=None):
    """Entropia naturalna świata gry: nieporządek natury i zdarzeń."""
    regions = state.get("regions", [])
    species = state.get("species", [])
    metrics = metrics or calculate_metrics(species, regions)

    field_entropies = {}
    for field in ("neon_level", "magic_level", "danger", "vegetation", "seismic_activity"):
        field_entropies[field] = _level_histogram_entropy([r.get(field, 0) for r in regions])
    region_disorder = _round(sum(field_entropies.values()) / max(1, len(field_entropies)))

    weather_probs = ((forecast or {}).get("weather") or {}).get("probabilities") or {}
    if weather_probs:
        weather_entropy = shannon_entropy(list(weather_probs.values()))
        weather_basis = "prognoza pogody Q-BRAIN"
    elif isinstance(signals, dict) and signals.get("weather"):
        weather = signals["weather"]
        weather_entropy = shannon_entropy([
            weather.get("rain", 0.0), weather.get("neon_storm", 0.0),
            weather.get("snow", 0.0), weather.get("clear", 0.25)])
        weather_basis = "sygnały emergentne pogody"
    else:
        event_title = str((state.get("event") or {}).get("title", ""))
        weather_entropy = 0.55 if "Burza" in event_title else 0.35
        weather_basis = "wydarzenie dnia (proxy)"

    seismic_regions = [r for r in regions if int(r.get("seismic_activity", 0)) > 0]
    destruction_pressure = _clamp(
        float(metrics.get("seismic_home_risk", 0.0)) * 0.55
        + float(metrics.get("instability", 0.0)) * 0.3
        + (0.15 if (state.get("event") or {}).get("seismic") else 0.0),
        0.0, 1.0)
    species_entropy = _clamp(
        0.55 * numeric_distribution_entropy([s.get("fitness", 1.0) for s in species], bins=6)
        + 0.45 * _dispersion([s.get("fitness", 1.0) for s in species]),
        0.0, 1.0)
    event_entropy = _clamp(
        (0.65 if (state.get("event") or {}).get("seismic") else 0.3)
        + float(metrics.get("risk", 0.0)) * 0.35,
        0.0, 1.0)
    corpse = _corpse_decay_entropy(state)

    components = {
        "region_disorder": region_disorder,
        "weather_entropy": _round(weather_entropy),
        "destruction_pressure": _round(destruction_pressure),
        "species_dispersion": _round(species_entropy),
        "event_chaos": _round(event_entropy),
        "corpse_decay": corpse,
    }
    weights = {"region_disorder": 0.3, "weather_entropy": 0.2, "destruction_pressure": 0.2,
               "species_dispersion": 0.15, "event_chaos": 0.15}
    total = sum(components[k] * w for k, w in weights.items())
    if corpse.get("available"):
        total = total * 0.9 + float(corpse["entropy"]) * 0.1
    return {
        "entropy": _round(_clamp(total, 0.0, 1.0)),
        "components": components,
        "field_entropies": field_entropies,
        "seismic_regions": len(seismic_regions),
        "weather_basis": weather_basis,
        "basis": "rozkłady pól regionów, pogoda, presja zniszczeń, dyspersja gatunków i chaos zdarzeń",
    }


def _novelty_seed(state):
    payload = f"{state.get('generation', 0)}:{len(state.get('regions', []))}:{len(state.get('species', []))}"
    return int(hashlib.sha256(payload.encode("utf-8")).hexdigest()[:12], 16)


def novelty_candidates(state, count=3):
    """Deterministyczne kandydatury nowości dla sztucznej entropii NEON-a."""
    seed = _novelty_seed(state)
    regions = [r.get("region") for r in state.get("regions", [])] or ["BielskoBiala"]
    kinds = ["wariant_ewolucji", "zdarzenie_swiata", "kandydat_emergentny", "mutacja_gatunku", "anomalia_neonowa"]
    candidates = []
    for index in range(max(0, int(count))):
        value = (seed >> (index * 7)) & 0xFFFF
        candidates.append({
            "kind": kinds[value % len(kinds)],
            "region": regions[value % len(regions)],
            "novelty": _round(0.35 + (value % 60) / 100.0),
            "epistemic_status": "simulation",
            "note": "kandydatura eksploracji NEON-a; nie jest faktem świata",
        })
    return candidates


def ensure_entropy_state(state):
    """Tworzy/uzupełnia gałąź qbrain.entropy (budżet sztucznej entropii)."""
    qbrain = state.get("qbrain") if isinstance(state.get("qbrain"), dict) else None
    if qbrain is None:
        qbrain = {}
        state["qbrain"] = qbrain
    entropy = qbrain.get("entropy")
    if not isinstance(entropy, dict):
        entropy = {}
        qbrain["entropy"] = entropy
    defaults = {
        "model": ENTROPY_MODEL,
        "version": ENTROPY_VERSION,
        "status": ENTROPY_STATUS,
        "target_entropy": TARGET_ENTROPY,
        "target_band": list(TARGET_BAND),
        "artificial_budget": DEFAULT_ARTIFICIAL_BUDGET,
        "artificial_injection": 0.0,
        "budget_spent_total": 0.0,
        "last_measurement": None,
        "last_decision": None,
        "history": [],
    }
    for key, value in defaults.items():
        if key not in entropy:
            entropy[key] = copy.deepcopy(value)
    return entropy


def measure_entropy(state, activations=None, projection=None, forecast=None,
                    signals=None, contract=None):
    """Mierzy entropię naturalną, poznawczą i emergentną bieżącego t."""
    _contract(contract)
    entropy_state = ensure_entropy_state(state)
    metrics = calculate_metrics(state.get("species", []), state.get("regions", []))
    natural = natural_entropy(state, forecast=forecast, signals=signals, metrics=metrics)
    neural = activation_entropy(activations if activations is not None else _proxy_activations(state))
    emergent = emergent_diversity_entropy(state, signals=signals)
    prediction = prediction_uncertainty_entropy(projection=projection, forecast=forecast)
    observed = _clamp(
        0.34 * natural["entropy"]
        + 0.2 * neural
        + 0.22 * emergent["entropy"]
        + 0.24 * prediction,
        0.0, 1.0)
    artificial_current = _clamp(float(entropy_state.get("artificial_injection", 0.0)), 0.0, 1.0)
    effective = _clamp(observed * (1.0 - 0.35 * artificial_current) + artificial_current * 0.55, 0.0, 1.0)
    # Sztuczna entropia podnosi entropię efektywną ku środkowi pasma, ale nie
    # zastępuje pomiaru: obserwowana entropia pozostaje raportowana osobno.
    if observed < TARGET_ENTROPY:
        effective = _clamp(observed + artificial_current * (TARGET_ENTROPY - observed), 0.0, 1.0)
    return {
        "ok": True,
        "model": ENTROPY_MODEL,
        "version": ENTROPY_VERSION,
        "status": ENTROPY_STATUS,
        "generation": int(state.get("generation", 0)),
        "timestamp": _now_iso(),
        "observed_entropy": _round(observed),
        "effective_entropy": _round(effective),
        "target_entropy": TARGET_ENTROPY,
        "target_band": list(TARGET_BAND),
        "natural": natural,
        "neural_activation_entropy": neural,
        "emergent_diversity": emergent,
        "prediction_uncertainty_entropy": prediction,
        "artificial": {
            "budget": _round(float(entropy_state.get("artificial_budget", DEFAULT_ARTIFICIAL_BUDGET))),
            "current_injection": _round(artificial_current),
            "budget_spent_total": _round(float(entropy_state.get("budget_spent_total", 0.0))),
        },
        "metrics_risk": metrics.get("risk"),
        "interpretation": "entropia jest mierzalnym nieporządkiem obliczeniowym gry; celem jest równowaga porządku i chaosu",
    }


def entropy_controller(measurement, state=None, budget=None):
    """Sterownik równowagi: zbyt nisko -> nowość, zbyt wysoko -> porządkowanie."""
    observed = float(measurement.get("observed_entropy", TARGET_ENTROPY))
    if budget is None:
        budget = (measurement.get("artificial") or {}).get("budget", DEFAULT_ARTIFICIAL_BUDGET)
    budget = _clamp(float(budget), 0.0, 1.0)
    deviation = observed - TARGET_ENTROPY
    if observed < LOW_ENTROPY_THRESHOLD:
        mode = "increase_artificial_entropy"
        desired = _clamp((TARGET_ENTROPY - observed) * 0.9, 0.05, 0.35)
        spend = _clamp(min(budget, desired), 0.0, 1.0)
        decision = {
            "mode": mode,
            "mode_pl": "świat zastygły: NEON zwiększa sztuczną entropię",
            "artificial_delta": _round(spend),
            "budget_spend": _round(spend),
            "budget_after": _round(_clamp(budget - spend + 0.05, 0.0, 1.0)),
            "threshold_modifier": -0.05,
            "sustain_modifier": -0.02,
            "decay_modifier": 0.04,
            "max_new_chains_modifier": 2,
            "intensity_modifier": 0.03,
            "scenario_temperature": _round(1.0 + spend * 0.6),
            "uncertainty_modifier": _round(spend * 0.08),
            "actions": [
                "zwiększ eksplorację wariantów ewolucji",
                "obniż próg wyłaniania łańcuchów emergentnych",
                "wstrzyknij kandydatury nowości zdarzeń",
                "spłaszcz prawdopodobieństwa scenariuszy (wyższa temperatura)",
            ],
            "novelty_candidates": novelty_candidates(state or {}, count=3) if state is not None else [],
        }
    elif observed > HIGH_ENTROPY_THRESHOLD:
        mode = "decrease_entropy_stabilize"
        strength = _clamp((observed - TARGET_ENTROPY) * 0.9, 0.05, 0.35)
        decision = {
            "mode": mode,
            "mode_pl": "chaos: NEON obniża entropię i porządkuje świat",
            "artificial_delta": _round(-strength),
            "budget_spend": 0.0,
            "budget_after": _round(_clamp(budget + 0.08, 0.0, 1.0)),
            "threshold_modifier": 0.06,
            "sustain_modifier": 0.04,
            "decay_modifier": -0.08,
            "max_new_chains_modifier": -3,
            "intensity_modifier": -0.03,
            "scenario_temperature": _round(max(0.65, 1.0 - strength * 0.5)),
            "uncertainty_modifier": _round(-strength * 0.05),
            "actions": [
                "podnieś próg wyłaniania łańcuchów emergentnych",
                "przyspiesz wygaszanie łańcuchów bez sygnałów",
                "preferuj wariant zrównoważony i reguły stabilizujące",
                "wyostrz prawdopodobieństwa scenariuszy (niższa temperatura)",
            ],
            "novelty_candidates": [],
        }
    else:
        decision = {
            "mode": "maintain_balance",
            "mode_pl": "równowaga porządku i chaosu: NEON utrzymuje budżet entropii",
            "artificial_delta": 0.0,
            "budget_spend": 0.0,
            "budget_after": _round(_clamp(budget + 0.03, 0.0, 1.0)),
            "threshold_modifier": 0.0,
            "sustain_modifier": 0.0,
            "decay_modifier": 0.0,
            "max_new_chains_modifier": 0,
            "intensity_modifier": 0.0,
            "scenario_temperature": 1.0,
            "uncertainty_modifier": 0.0,
            "actions": ["utrzymuj bieżące reguły emergencji i predykcji"],
            "novelty_candidates": [],
        }
    decision.update({
        "observed_entropy": _round(observed),
        "target_entropy": TARGET_ENTROPY,
        "target_band": list(TARGET_BAND),
        "deviation": _round(deviation),
        "advantage_note": "decyzja budżetu entropii jest mierzalna: pomiar -> akcja -> ponowny pomiar w kolejnym pokoleniu",
    })
    return decision


def entropy_prediction_context(state, projection=None, forecast=None, activations=None, signals=None):
    """Kontekst entropii dla predykcji: temperatura scenariuszy i niepewność."""
    measurement = measure_entropy(
        state, activations=activations, projection=projection,
        forecast=forecast, signals=signals)
    decision = entropy_controller(measurement, state=state)
    return {
        "measurement": measurement,
        "decision": decision,
        "scenario_temperature": decision["scenario_temperature"],
        "uncertainty_modifier": decision["uncertainty_modifier"],
        "observed_entropy": measurement["observed_entropy"],
        "effective_entropy": measurement["effective_entropy"],
        "mode": decision["mode"],
    }


def entropy_signal_for_emergent(state, signals=None):
    """Sygnał entropii dla ewaluacji emergentnej (progi, budżet łańcuchów, zanik)."""
    measurement = measure_entropy(state, signals=signals)
    decision = entropy_controller(measurement, state=state)
    return {
        "measurement": measurement,
        "decision": decision,
        "threshold_modifier": decision["threshold_modifier"],
        "sustain_modifier": decision["sustain_modifier"],
        "decay_modifier": decision["decay_modifier"],
        "max_new_chains_modifier": decision["max_new_chains_modifier"],
        "intensity_modifier": decision["intensity_modifier"],
        "novelty_candidates": decision.get("novelty_candidates", []),
    }


def measure_and_control_entropy(state, activations=None, projection=None, forecast=None,
                                signals=None, record=False, register_decision=False,
                                contract=None):
    """Pomiar + decyzja sterownika; opcjonalnie zapis i księga odpowiedzialności."""
    measurement = measure_entropy(
        state, activations=activations, projection=projection,
        forecast=forecast, signals=signals, contract=contract)
    decision = entropy_controller(measurement, state=state)
    result = {"ok": True, "measurement": measurement, "decision": decision,
              "recorded": bool(record), "decision_id": None}
    if record:
        entropy_state = ensure_entropy_state(state)
        entropy_state["artificial_budget"] = decision["budget_after"]
        entropy_state["artificial_injection"] = _round(_clamp(
            float(entropy_state.get("artificial_injection", 0.0)) + float(decision["artificial_delta"]), 0.0, 1.0))
        entropy_state["budget_spent_total"] = _round(
            float(entropy_state.get("budget_spent_total", 0.0)) + float(decision["budget_spend"]))
        entropy_state["last_measurement"] = copy.deepcopy(measurement)
        entropy_state["last_decision"] = copy.deepcopy(decision)
        entropy_state["history"] = (entropy_state.get("history") or []) + [{
            "generation": measurement["generation"],
            "timestamp": measurement["timestamp"],
            "observed_entropy": measurement["observed_entropy"],
            "effective_entropy": measurement["effective_entropy"],
            "mode": decision["mode"],
            "artificial_delta": decision["artificial_delta"],
            "budget_after": decision["budget_after"],
        }]
        entropy_state["history"] = entropy_state["history"][-ENTROPY_HISTORY_MAX:]
    if register_decision and decision["mode"] != "maintain_balance":
        from ..responsibility.consequence_tracker import ConsequenceTracker

        entry = ConsequenceTracker(state, contract=contract).track_entropy_budget_decision(
            measurement, decision)
        result["decision_id"] = (entry or {}).get("id")
        result["ledger_entry"] = entry
    return result


def entropy_summary(state):
    entropy_state = ensure_entropy_state(state)
    last = entropy_state.get("last_measurement") or {}
    decision = entropy_state.get("last_decision") or {}
    return {
        "model": ENTROPY_MODEL,
        "version": ENTROPY_VERSION,
        "observed_entropy": last.get("observed_entropy"),
        "effective_entropy": last.get("effective_entropy"),
        "mode": decision.get("mode"),
        "artificial_budget": entropy_state.get("artificial_budget"),
        "artificial_injection": entropy_state.get("artificial_injection"),
        "target_band": list(TARGET_BAND),
        "status": ENTROPY_STATUS,
    }


__all__ = [
    "ENTROPY_MODEL", "ENTROPY_VERSION", "TARGET_ENTROPY", "TARGET_BAND",
    "LOW_ENTROPY_THRESHOLD", "HIGH_ENTROPY_THRESHOLD", "shannon_entropy",
    "categorical_entropy", "numeric_distribution_entropy", "activation_entropy",
    "prediction_uncertainty_entropy", "emergent_diversity_entropy",
    "natural_entropy", "novelty_candidates", "ensure_entropy_state",
    "measure_entropy", "entropy_controller", "entropy_prediction_context",
    "entropy_signal_for_emergent", "measure_and_control_entropy", "entropy_summary",
]
