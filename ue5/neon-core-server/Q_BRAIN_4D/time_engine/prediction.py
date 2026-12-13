#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Predykcja Q-BRAIN 4D: symulacja przyszłych stanów (Pierścień B).

Pierścień B jest prospektywny: obraca się obliczeniowo w przeciwną stronę
niż Pierścień A i generuje scenariusze przyszłości w zmiennej ``t`` —
projekcje wariantów ewolucji (domyślnie 5 pokoleń), prognozy regionów,
sejsmiki, migracji i pogody oraz symulacje konsekwencji czynów graczy.
Wszystkie wyniki predykcji są oznaczone jako ``prediction``/``simulation``
z rosnącą niepewnością; nigdy nie są zapisywane jako fakty zaobserwowane.
Scenariusze niewybrane trafiają do pamięci kontrfaktycznej.
"""

from __future__ import annotations

import copy
import math
import random
from datetime import timedelta

from ..core.coordinate_system import (
    ATTO_SLOTS_PER_GENERATION,
    EPISTEMIC_PREDICTION,
    EPISTEMIC_SIMULATION,
    MODEL_DEFINITION,
    MODEL_NAME,
    REGION_FIELDS,
    TimeStepParameters,
    clamp_value as _clamp,
    date_value as _date_value,
    merge_contract as _contract,
    region_display as _region_display,
    round_value as _round,
    seismic_max as _seismic_max,
    seismic_regions as _seismic_regions,
)
from ..core.state_engine import calculate_metrics, projection_summary
from .retrospection import historical_region_slopes as _historical_region_slopes

try:
    import archipelago as _archipelago
except Exception:  # pragma: no cover
    _archipelago = None

EVENT_POOL = [
    ("Burza neonowa", "Neonowe wyładowania rozświetlają ruiny. Stworzenia są niespokojne."),
    ("Przebudzenie run", "Runy pulsują magią. Świetliki krążą nad ruinami."),
    ("Migracja stworzeń", "Stada przemieszczają się w stronę cieplejszych ruin i neonowych schronień."),
    ("Anomalia magiczna", "Magia gęstnieje w powietrzu. Zaklęcia są silniejsze, ale mniej stabilne."),
    ("Cisza po upadku", "Spokojny dzień. Dobry czas na zbieranie i budowę."),
]
TRAIT_POOL = [
    "odporność na mróz",
    "cichy krok",
    "kamuflaż neonowy",
    "świetlista aura",
    "szybka regeneracja",
    "wrażliwość na magię",
]
NEW_SPECIES_POOL = ["Kruk runiczny", "Neonowy jeleń", "Rdzawy pająk", "Mglisty upiór"]
MONTH_BASE_TEMPERATURE = [-2.0, 0.0, 4.0, 9.0, 14.0, 17.0, 19.0, 19.0, 14.0, 9.0, 4.0, 0.0]
REGION_TEMPERATURE_CORRECTION = {
    "BielskoBiala": -1.5,
    "Rzeszow": -1.0,
    "Kielce": -0.5,
    "Bialystok": -1.5,
    "Olsztyn": -1.0,
    "Lublin": -0.5,
    "Wroclaw": 1.0,
    "ZielonaGora": 1.0,
    "Szczecin": 0.5,
    "Poznan": 0.5,
    "Warszawa": 0.5,
    "Gdansk": 0.5,
    "Katowice": 0.5,
}


def _shift_seismic_activity(regions, rng, contract):
    always_safe = set(contract["always_seismic_safe"])
    for region in regions:
        if region.get("region") in always_safe:
            region["seismic_activity"] = 0
            continue
        activity = int(region.get("seismic_activity", 0))
        if activity > 0:
            region["seismic_activity"] = _clamp(activity + rng.randint(-1, 1), 0, 10)
        elif rng.random() < 0.05:
            region["seismic_activity"] = rng.randint(1, 3)
    while len(_seismic_regions(regions)) > _seismic_max(len(regions)):
        weakest = min(_seismic_regions(regions), key=lambda r: int(r["seismic_activity"]))
        weakest["seismic_activity"] = 0
    if len(_seismic_regions(regions)) < 1:
        candidates = [r for r in regions if r.get("region") not in always_safe]
        if candidates:
            most_dangerous = max(candidates, key=lambda r: int(r.get("danger", 0)))
            most_dangerous["seismic_activity"] = 2


def _project_event(step_date, regions, contract):
    rng = random.Random(step_date.year * 372 + step_date.month * 31 + step_date.day)
    seismic = _seismic_regions(regions)
    if seismic:
        max_activity = max(int(r["seismic_activity"]) for r in seismic)
        if rng.random() < 0.06 + max_activity * 0.02:
            quake_region = seismic[rng.randint(0, len(seismic) - 1)]
            magnitude = _round(_clamp(
                2.0 + int(quake_region["seismic_activity"]) * 0.6 + rng.uniform(0.0, 1.5),
                1.0, 9.0), 1)
            display = _region_display(quake_region["region"], contract)
            return {
                "title": "Wstrząs sejsmiczny",
                "description": (
                    f"Ziemia drży pod ruinami regionu {display}. Magnituda {magnitude:.1f}. "
                    "Stworzenia uciekają, a runiczne szczeliny otwierają się w gruncie."
                ),
                "region": quake_region["region"],
                "occurred_at": f"{step_date.isoformat()}T00:00:00",
                "seismic": True,
                "magnitude": magnitude,
            }
    title, description = EVENT_POOL[rng.randint(0, len(EVENT_POOL) - 1)]
    region_names = [r["region"] for r in regions] or ["BielskoBiala"]
    return {
        "title": title,
        "description": description,
        "region": region_names[rng.randint(0, len(region_names) - 1)],
        "occurred_at": f"{step_date.isoformat()}T00:00:00",
        "seismic": False,
        "magnitude": 0.0,
    }


def _apply_projected_earthquake(regions, event):
    if not event.get("seismic"):
        return
    for region in regions:
        if region.get("region") == event.get("region"):
            region["magic_level"] = _clamp(int(region["magic_level"]) + 1, 0, 10)
            region["vegetation"] = _clamp(int(region["vegetation"]) - 1, 0, 10)
            region["danger"] = _clamp(int(region["danger"]) + 1, 0, 10)
            return


def _simulate_step(sim, variant_index, rng, projected_generation, step_date, contract):
    """Jeden krok projekcji; kolejność losowań odpowiada zastosowaniu wariantu w rdzeniu."""
    species = sim["species"]
    regions = sim["regions"]
    scale = contract["variant_mutation_scales"][variant_index]
    leader_name = None
    leader_fitness = -1.0
    for item in species:
        fitness = float(item.get("fitness", 1.0))
        if fitness > leader_fitness:
            leader_fitness = fitness
            leader_name = item.get("name")
    winter = step_date.month in (12, 1, 2)

    species_changes = []
    for item in species:
        before = float(item.get("fitness", 1.0))
        drift = rng.uniform(-scale, scale)
        # Zabezpieczenia Q-BRAIN: decyzja uwzględnia trajektorię, nie tylko losowy dryf.
        if leader_fitness > 1.3 and item.get("name") == leader_name and drift > 0:
            drift *= 0.45
        if before < 0.7:
            drift = max(drift, -0.01) + 0.015
        if winter and "wytrzymałość" in item.get("traits", []):
            drift = max(drift, -0.05)
        item["fitness"] = _round(_clamp(before + drift, 0.3, 2.0), 4)
        new_traits = []
        if item["fitness"] > 1.15 and rng.random() < 0.35:
            trait = TRAIT_POOL[rng.randint(0, len(TRAIT_POOL) - 1)]
            if trait not in item.setdefault("traits", []):
                item["traits"].append(trait)
                new_traits.append(trait)
        species_changes.append({
            "name": item.get("name"),
            "fitness_before": before,
            "fitness_after": item["fitness"],
            "new_traits": new_traits,
        })

    new_species = None
    if projected_generation % 3 == 0 and len(species) < 8:
        name = NEW_SPECIES_POOL[rng.randint(0, len(NEW_SPECIES_POOL) - 1)]
        if all(s.get("name") != name for s in species):
            new_species = {"name": name, "fitness": 1.02, "traits": ["nowa nisza"]}
            species.append(copy.deepcopy(new_species))

    region_change_total = 0
    region_changes = []
    for region in regions:
        changes = {}
        for field in REGION_FIELDS:
            before = int(region.get(field, 0))
            after = _clamp(before + rng.randint(-1, 1), 0, 10)
            region[field] = after
            if after != before:
                region_change_total += abs(after - before)
                changes[field] = {"before": before, "after": after}
        if changes:
            region_changes.append({"region": region.get("region"), "changes": changes})

    _shift_seismic_activity(regions, rng, contract)
    event = _project_event(step_date, regions, contract)
    _apply_projected_earthquake(regions, event)
    metrics = calculate_metrics(species, regions, region_change_total)
    return {
        "generation": projected_generation,
        "date": step_date.isoformat(),
        "epistemic_status": EPISTEMIC_SIMULATION,
        "metrics": metrics,
        "event": event,
        "species": [
            {"name": s.get("name"), "fitness": s.get("fitness"), "traits": list(s.get("traits", []))}
            for s in species
        ],
        "region_levels": {
            r["region"]: [
                int(r.get("neon_level", 0)), int(r.get("magic_level", 0)),
                int(r.get("danger", 0)), int(r.get("vegetation", 0)),
                int(r.get("seismic_activity", 0)),
            ]
            for r in regions
        },
        "species_changes": species_changes,
        "new_species": new_species,
        "region_changes": region_changes,
    }


def _variant_risks(points, final_species, final_regions, contract):
    risks = []
    min_fitness = min((p["metrics"]["min_fitness"] for p in points), default=1.0)
    max_risk = max((p["metrics"]["risk"] for p in points), default=0.0)
    max_instability = max((p["metrics"]["instability"] for p in points), default=0.0)
    max_home_risk = max((p["metrics"]["seismic_home_risk"] for p in points), default=0.0)
    max_leader_gap = max((p["metrics"]["leader_gap"] for p in points), default=0.0)
    weak = [s for s in final_species if float(s.get("fitness", 1.0)) < 0.7]
    critical = [s for s in final_species if float(s.get("fitness", 1.0)) < 0.45]
    if critical:
        risks.append("ryzyko krytycznego spadku gatunku: " + ", ".join(
            f"{s['name']} ({float(s['fitness']):.2f})" for s in critical))
    elif weak:
        risks.append("słabe gatunki w horyzoncie projekcji: " + ", ".join(
            f"{s['name']} ({float(s['fitness']):.2f})" for s in weak))
    if min_fitness < 0.45:
        risks.append(f"minimalny fitness trajektorii spada do {min_fitness:.2f}")
    if max_leader_gap > 0.45:
        risks.append(f"przewaga lidera rośnie do {max_leader_gap:.2f} ponad średnią")
    if max_home_risk > 0.55:
        risks.append(f"ryzyko sejsmiczne dla domów osiąga {max_home_risk:.2f}")
    if max_instability > 0.55:
        risks.append(f"niestabilność regionów osiąga {max_instability:.2f}")
    high_danger = [r for r in final_regions if int(r.get("danger", 0)) >= 7]
    if high_danger:
        risks.append("regiony o wysokim zagrożeniu na końcu projekcji: " + ", ".join(
            _region_display(r["region"], contract) for r in high_danger))
    if max_risk > 0.65:
        risks.append(f"maksymalne ryzyko trajektorii wynosi {max_risk:.2f}")
    if not risks:
        risks.append("brak krytycznych ryzyk w horyzoncie projekcji; pozostaje niepewność modelu")
    return risks


def _simulate_variant(state, variant_index, generations, contract, base_seed, current_date, steps=None,
                      entropy_uncertainty_modifier=0.0, qpy_uncertainty_modifier=0.0,
                      qpy_risk_penalty=0.0, execution_mode="atto"):
    sim = {
        "species": copy.deepcopy(state.get("species", [])),
        "regions": copy.deepcopy(state.get("regions", [])),
    }
    rng = random.Random(base_seed + variant_index * 100003)
    points = []
    current_generation = int(state.get("generation", 0))
    steps = steps or TimeStepParameters(horizon_generations=generations)
    scale = contract["variant_mutation_scales"][variant_index]
    # Atto: kroki wariantu są zdarzeniami na siatce atto. Tryb atto
    # przeskakuje puste sloty; tryb step_by_step iteruje wszystkie sloty.
    # Kolejność wywołań _simulate_step i RNG jest identyczna, więc wynik
    # liczbowy jest identyczny — różni się tylko liczba wykonanych kroków.
    events = {
        int((step - 1) * ATTO_SLOTS_PER_GENERATION + 1 + variant_index): step
        for step in range(1, generations + 1)
    }
    executed_steps = 0
    executed_events = 0
    jumps = 0

    def run_step(step):
        nonlocal executed_events
        projected_generation = current_generation + step
        step_date = current_date + timedelta(days=step - 1)
        point = _simulate_step(sim, variant_index, rng, projected_generation, step_date, contract)
        point["t_offset"] = step
        horizon_scale = math.sqrt(step / max(1, generations))
        point["uncertainty"] = _round(_clamp(
            steps.uncertainty_at(step, scale)
            + float(entropy_uncertainty_modifier) * horizon_scale
            + float(qpy_uncertainty_modifier) * horizon_scale,
            0.0, 0.85))
        point["atto"] = {
            "slot": int((step - 1) * ATTO_SLOTS_PER_GENERATION + 1 + variant_index),
            "slots_per_generation": ATTO_SLOTS_PER_GENERATION,
            "execution_mode": execution_mode,
        }
        points.append(point)
        executed_events += 1

    if execution_mode == "step_by_step":
        total_slots = int(generations * ATTO_SLOTS_PER_GENERATION)
        for slot in range(total_slots + 1):
            executed_steps += 1
            if slot in events:
                run_step(events[slot])
    else:
        previous_slot = 0
        for slot in sorted(events):
            if slot > previous_slot:
                jumps += 1
            executed_steps += 1
            run_step(events[slot])
            previous_slot = slot

    discounted_utility = 0.0
    for point in points:
        discounted_utility += point["metrics"]["utility"] / (1.0 + 0.08 * point["t_offset"])
    max_risk = max((p["metrics"]["risk"] for p in points), default=0.0)
    terminal_risk = points[-1]["metrics"]["risk"] if points else 0.0
    avg_uncertainty = sum(p["uncertainty"] for p in points) / max(1, len(points))
    min_fitness = min((p["metrics"]["min_fitness"] for p in points), default=1.0)
    decision_score = (
        discounted_utility - 3.0 * max_risk - 1.5 * terminal_risk
        - 0.5 * avg_uncertainty - float(qpy_risk_penalty)
    )
    rejected = min_fitness < 0.45 or max_risk > 0.78 or any(
        p["metrics"]["critical_species_count"] > 0 for p in points)
    risks = _variant_risks(points, sim["species"], sim["regions"], contract)
    if rejected:
        risks.insert(0, "wariant odrzucony przez Q-BRAIN: trajektoria przekracza próg bezpieczeństwa")
    return {
        "index": variant_index,
        "name": contract["variant_names"][variant_index],
        "mutation_scale": contract["variant_mutation_scales"][variant_index],
        "epistemic_status": EPISTEMIC_SIMULATION,
        "decision_score": _round(decision_score),
        "score": _round(decision_score),
        "max_risk": _round(max_risk),
        "terminal_risk": _round(terminal_risk),
        "min_fitness": _round(min_fitness),
        "avg_uncertainty": _round(avg_uncertainty),
        "rejected": rejected,
        "risks": risks,
        "points": points,
        "final_species": copy.deepcopy(sim["species"]),
        "final_regions": copy.deepcopy(sim["regions"]),
        "atto_execution": {
            "mode": execution_mode,
            "executed_steps": int(executed_steps),
            "executed_events": int(executed_events),
            "jumps": int(jumps),
            "slots_per_generation": ATTO_SLOTS_PER_GENERATION,
            "skipped_steps": int(max(0, generations * ATTO_SLOTS_PER_GENERATION + 1 - executed_steps)) if execution_mode != "step_by_step" else 0,
            "note": "Atto przeskakuje puste sloty do następnej funkcji kroku; wynik jest identyczny jak krok-po-kroku.",
        },
    }


def project_variants(state, generations=5, variant_indices=None, contract=None,
                     base_seed=None, current_date=None, time_steps=None,
                     entropy_modulation=True, qpy_control=True, execution_mode="atto",
                     input_signals=None):
    """Projekcja wariantów ewolucji na N pokoleń; nie mutuje stanu świata."""
    contract = _contract(contract)
    try:
        generations = int(generations)
    except (TypeError, ValueError):
        generations = 5
    generations = int(_clamp(generations, 1, 25))
    current_date = _date_value(current_date)
    current_generation = int(state.get("generation", 0))
    if base_seed is None:
        base_seed = current_date.year * 10000 + current_date.month * 100 + current_date.day + (current_generation + 1) * 7919
    if variant_indices is None:
        variant_indices = [0, 1, 2]
    clean_indices = []
    for value in variant_indices:
        try:
            index = int(value)
        except (TypeError, ValueError):
            continue
        if 0 <= index <= 2 and index not in clean_indices:
            clean_indices.append(index)
    if not clean_indices:
        clean_indices = [0, 1, 2]
    steps = time_steps or TimeStepParameters(horizon_generations=generations)
    execution_mode = execution_mode if execution_mode in ("atto", "step_by_step") else "atto"

    entropy_context = None
    entropy_uncertainty_modifier = 0.0
    scenario_temperature = 1.0
    if entropy_modulation:
        try:
            from ..core.entropy import entropy_prediction_context

            entropy_context = entropy_prediction_context(state)
            entropy_uncertainty_modifier = float(entropy_context.get("uncertainty_modifier", 0.0))
            scenario_temperature = float(entropy_context.get("scenario_temperature", 1.0))
        except Exception:
            entropy_context = None
    qpy_context = None
    qpy_uncertainty_modifier = 0.0
    qpy_risk_penalty = 0.0
    if qpy_control:
        try:
            from ..geometry.qpy_control import qpy_control_context

            qpy_context = qpy_control_context(
                state, input_signals=input_signals, entropy=entropy_context)
            control = qpy_context.get("control") or {}
            qpy_uncertainty_modifier = float(control.get("uncertainty_modifier", 0.0))
            qpy_risk_penalty = float(control.get("risk_penalty", 0.0))
            scenario_temperature *= float(control.get("scenario_temperature", 1.0))
        except Exception:
            qpy_context = None
    scenario_temperature = _clamp(scenario_temperature, 0.35, 2.5)

    variants = [
        _simulate_variant(
            state, index, generations, contract, int(base_seed), current_date, steps=steps,
            entropy_uncertainty_modifier=entropy_uncertainty_modifier,
            qpy_uncertainty_modifier=qpy_uncertainty_modifier,
            qpy_risk_penalty=qpy_risk_penalty,
            execution_mode=execution_mode)
        for index in clean_indices
    ]
    acceptable = [v for v in variants if not v["rejected"]]
    if acceptable:
        recommended = max(acceptable, key=lambda v: v["decision_score"])
        forced = False
    else:
        recommended = min(variants, key=lambda v: (v["max_risk"], -v["decision_score"]))
        forced = True
    runner_up = None
    others = [v for v in variants if v["index"] != recommended["index"]]
    if others:
        runner_up = max(others, key=lambda v: v["decision_score"])
    rejected_names = [v["name"] for v in variants if v["rejected"]]
    reason = (
        f"Q-BRAIN 4D porównał trajektorie {generations} pokoleń. "
        f"Wariant {recommended['name']} ma wynik decyzyjny {recommended['decision_score']:.2f}, "
        f"maksymalne ryzyko {recommended['max_risk']:.2f} i minimalny fitness {recommended['min_fitness']:.2f}."
    )
    if runner_up:
        reason += (
            f" Najbliższy konkurent: {runner_up['name']} "
            f"({runner_up['decision_score']:.2f}, ryzyko {runner_up['max_risk']:.2f})."
        )
    if rejected_names:
        reason += " Odrzucone warianty: " + ", ".join(rejected_names) + "."
    if forced:
        reason += " Wszystkie warianty przekroczyły próg bezpieczeństwa; wybrano najmniejsze ryzyko."

    # Prawdopodobieństwa scenariuszy Pierścienia B: softmax wyników decyzyjnych
    # wariantów nieodrzuconych (reprezentacja obliczeniowa, nie pewność).
    scores = [v["decision_score"] for v in variants]
    top = max(scores) if scores else 0.0
    weights = [
        math.exp(min(20.0, (s - top) / scenario_temperature)) if not v["rejected"] else 0.0
        for s, v in zip(scores, variants)
    ]
    total_weight = sum(weights) or 1.0
    scenario_probabilities = [
        {
            "index": v["index"],
            "name": v["name"],
            "probability": _round(w / total_weight),
            "epistemic_status": EPISTEMIC_PREDICTION,
        }
        for v, w in zip(variants, weights)
    ]

    return {
        "ok": True,
        "model": MODEL_NAME,
        "definition": MODEL_DEFINITION,
        "ring": "B_prospective",
        "epistemic_status": EPISTEMIC_SIMULATION,
        "simulation_only": True,
        "world_mutated": False,
        "current_t": {
            "generation": current_generation,
            "date": current_date.isoformat(),
        },
        "horizon_generations": generations,
        "time_steps": steps.as_dict(),
        "base_seed": int(base_seed),
        "entropy": entropy_context,
        "entropy_modulation": bool(entropy_modulation),
        "qpy_control": qpy_context,
        "scenario_temperature": _round(scenario_temperature),
        "atto_execution": {
            "mode": execution_mode,
            "executed_steps": sum(int((v.get("atto_execution") or {}).get("executed_steps", 0)) for v in variants),
            "executed_events": sum(int((v.get("atto_execution") or {}).get("executed_events", 0)) for v in variants),
            "skipped_steps": sum(int((v.get("atto_execution") or {}).get("skipped_steps", 0)) for v in variants),
            "slots_per_generation": ATTO_SLOTS_PER_GENERATION,
            "note": "Atto przeskakuje puste sloty do następnej funkcji kroku wariantu; wynik identyczny jak krok-po-kroku.",
        },
        "variants": variants,
        "scenario_probabilities": scenario_probabilities,
        "recommended_variant": {
            "index": recommended["index"],
            "name": recommended["name"],
            "decision_score": recommended["decision_score"],
            "max_risk": recommended["max_risk"],
            "min_fitness": recommended["min_fitness"],
            "forced_by_safety": forced,
        },
        "decision_reason": reason,
        "uncertainty_note": (
            "Projekcja jest scenariuszem obliczeniowym w zmiennej czasu t; "
            "niepewność rośnie wraz z horyzontem i nie jest gwarancją przyszłości."
        ),
    }


def _seismic_probability(activity, danger):
    if activity <= 0:
        return 0.0
    return _clamp(0.06 + activity * 0.025 + danger * 0.005, 0.0, 0.65)


def _risk_level(probability, activity):
    if activity <= 0:
        return "bezpieczny"
    if probability >= 0.75:
        return "wysokie"
    if probability >= 0.45:
        return "podwyższone"
    if probability >= 0.2:
        return "umiarkowane"
    return "niskie"


def species_region_affinity(species, region):
    """Powinowactwo gatunku do regionu (cechy × poziomy regionu)."""
    traits = set(species.get("traits", []))
    score = 0.0
    neon = int(region.get("neon_level", 0))
    magic = int(region.get("magic_level", 0))
    danger = int(region.get("danger", 0))
    vegetation = int(region.get("vegetation", 0))
    name = region.get("region")
    if "wrażliwość na magię" in traits or "magia" in traits:
        score += magic * 0.55
    if "świetlista aura" in traits:
        score += magic * 0.3 + neon * 0.25
    if "kamuflaż neonowy" in traits or "świecące oczy" in traits:
        score += neon * 0.45
    if "cichy krok" in traits:
        score += vegetation * 0.4
    if "wytrzymałość" in traits:
        score += danger * 0.3 + vegetation * 0.1
    if "odporność na mróz" in traits:
        score += 1.2 if name in {"Bialystok", "Olsztyn", "BielskoBiala", "Rzeszow", "Gdansk"} else 0.1
    if "lot" in traits or "inteligencja" in traits:
        score += magic * 0.3 + neon * 0.2
    if "szybkość" in traits or "nocny łowca" in traits:
        score += danger * 0.2 + (10 - vegetation) * 0.12
    if "powolność" in traits:
        score += vegetation * 0.35 - danger * 0.1
    if "ulotność" in traits:
        score += magic * 0.25 + vegetation * 0.2
    score += float(species.get("fitness", 1.0)) * 0.15
    return score


def _species_region_affinity(species, region):
    return species_region_affinity(species, region)


def _migration_forecast(state, projection, contract):
    """Prognoza migracji z regułami archipelagu (wyspy, morze, mosty, portale)."""
    recommended_index = projection["recommended_variant"]["index"]
    variant = next(v for v in projection["variants"] if v["index"] == recommended_index)
    current_regions = state.get("regions", [])
    final_regions = variant["final_regions"]
    final_species = {s["name"]: s for s in variant["final_species"]}
    migrations = []
    for species in state.get("species", []):
        current_best = max(current_regions, key=lambda r: species_region_affinity(species, r), default=None)
        projected_species = final_species.get(species["name"], species)
        if not current_best:
            continue
        can_fly = bool(_archipelago and _archipelago.species_can_fly(species))
        ranked = sorted(final_regions, key=lambda r: species_region_affinity(projected_species, r), reverse=True)
        projected_best = None
        route = None
        for candidate in ranked:
            if _archipelago is None:
                projected_best = candidate
                route = {"feasible": True, "mode": "land", "legs": [], "total_minutes": 0, "islands": []}
                break
            candidate_route = _archipelago.find_route(
                current_best["region"], candidate["region"], allow_portal=False, can_fly=can_fly)
            if candidate_route["feasible"]:
                projected_best = candidate
                route = candidate_route
                break
        if projected_best is None:
            for candidate in ranked:
                candidate_route = _archipelago.find_route(
                    current_best["region"], candidate["region"], allow_portal=True, can_fly=can_fly)
                if candidate_route["feasible"]:
                    projected_best = candidate
                    route = candidate_route
                    break
        if projected_best is None:
            continue
        current_score = species_region_affinity(species, current_best)
        projected_score = species_region_affinity(projected_species, projected_best)
        fitness_delta = float(projected_species.get("fitness", 1.0)) - float(species.get("fitness", 1.0))
        movement_pressure = _clamp(abs(projected_score - current_score) / 6.0 + abs(fitness_delta), 0.0, 0.85)
        if projected_best["region"] != current_best["region"]:
            movement_pressure = _clamp(movement_pressure + 0.18, 0.0, 0.85)
        if route["mode"] == "portal":
            movement_pressure = _clamp(movement_pressure * 0.5, 0.0, 0.85)
        elif route["mode"] in ("sea", "mixed"):
            movement_pressure = _clamp(movement_pressure * 0.8, 0.0, 0.85)
        migrations.append({
            "species": species["name"],
            "model_inferred_current_region": current_best["region"],
            "model_inferred_current_region_pl": _region_display(current_best["region"], contract),
            "projected_region": projected_best["region"],
            "projected_region_pl": _region_display(projected_best["region"], contract),
            "from_island": _archipelago.island_of(current_best["region"]) if _archipelago else None,
            "to_island": _archipelago.island_of(projected_best["region"]) if _archipelago else None,
            "from_island_pl": _archipelago.island_display(current_best["region"]) if _archipelago else None,
            "to_island_pl": _archipelago.island_display(projected_best["region"]) if _archipelago else None,
            "migration_mode": route["mode"],
            "route": route["legs"],
            "travel_minutes": route["total_minutes"],
            "can_fly": can_fly,
            "movement_likelihood": _round(movement_pressure),
            "fitness_before": species.get("fitness"),
            "fitness_projected": projected_species.get("fitness"),
            "basis": "cechy gatunku, fitness, poziomy regionów oraz reguły archipelagu (morze/most/portal; lot dla kruków)",
            "observation_status": "wniosek modelu, nie bezpośrednia obserwacja pozycji stworzeń",
            "epistemic_status": EPISTEMIC_PREDICTION,
        })
    return migrations


def _weather_probabilities(month, avg_neon, avg_magic, avg_vegetation, event_title):
    if event_title == "Burza neonowa":
        return {"Clear": 0.0, "Rain": 0.0, "Snow": 0.0, "NeonStorm": 1.0}
    if month in (12, 1, 2):
        probs = {"Clear": 0.18, "Rain": 0.42, "Snow": 0.32, "NeonStorm": 0.08}
    elif month in (6, 7, 8):
        probs = {"Clear": 0.25, "Rain": 0.50, "Snow": 0.0, "NeonStorm": 0.25}
    else:
        probs = {"Clear": 0.22, "Rain": 0.52, "Snow": 0.04, "NeonStorm": 0.22}
    probs["NeonStorm"] += max(0.0, (avg_magic - 2.0) * 0.02 + (avg_neon - 2.0) * 0.01)
    probs["Rain"] += max(0.0, (avg_vegetation - 2.0) * 0.008)
    if month in (12, 1, 2):
        probs["Snow"] += max(0.0, (2.0 - avg_neon) * 0.01)
    total = sum(max(0.0, v) for v in probs.values()) or 1.0
    return {k: _round(max(0.0, v) / total) for k, v in probs.items()}


def _temperature_estimate(region, month, weather_probs):
    temperature = MONTH_BASE_TEMPERATURE[_clamp(month - 1, 0, 11)]
    temperature += REGION_TEMPERATURE_CORRECTION.get(region.get("region"), 0.0)
    temperature += int(region.get("neon_level", 0)) * 0.3
    temperature -= int(region.get("vegetation", 0)) * 0.2
    temperature += weather_probs.get("Snow", 0.0) * -2.0
    temperature += weather_probs.get("Rain", 0.0) * -1.0
    temperature += weather_probs.get("NeonStorm", 0.0) * 1.0
    return _round(temperature, 2)


def forecast(state, horizon_generations=5, horizon_days=7, contract=None, current_date=None,
             entropy_modulation=True, qpy_control=True, execution_mode="atto", input_signals=None):
    """Prognoza Q-BRAIN: regiony, sejsmika, migracje i pogoda w horyzoncie czasu."""
    contract = _contract(contract)
    current_date = _date_value(current_date)
    try:
        horizon_days = int(horizon_days)
    except (TypeError, ValueError):
        horizon_days = 7
    horizon_days = int(_clamp(horizon_days, 1, 31))
    projection = project_variants(
        state, generations=horizon_generations, contract=contract, current_date=current_date,
        entropy_modulation=entropy_modulation, qpy_control=qpy_control,
        execution_mode=execution_mode, input_signals=input_signals)
    recommended_index = projection["recommended_variant"]["index"]
    variant = next(v for v in projection["variants"] if v["index"] == recommended_index)
    final_by_region = {r["region"]: r for r in variant["final_regions"]}
    slopes = _historical_region_slopes(state)
    horizon = projection["horizon_generations"]

    region_forecasts = []
    for region in state.get("regions", []):
        name = region["region"]
        projected = final_by_region.get(name, region)
        projected_levels = {}
        trends = {}
        for field in REGION_FIELDS + ("seismic_activity",):
            current_value = int(region.get(field, 0))
            projected_value = int(projected.get(field, current_value))
            projected_levels[field] = projected_value
            historical_slope = slopes.get(name, {}).get(field)
            projected_slope = (projected_value - current_value) / max(1, horizon)
            trends[field] = {
                "per_generation": _round(historical_slope if historical_slope is not None else projected_slope),
                "source": "historia snapshotów" if historical_slope is not None else "projekcja Q-BRAIN",
                "delta_horizon": projected_value - current_value,
            }

        survival_probability = 1.0
        strong_survival_probability = 1.0
        expected_magnitudes = []
        for point in variant["points"]:
            levels = point["region_levels"].get(name, [0, 0, 0, 0, 0])
            activity = int(levels[4])
            danger = int(levels[2])
            p = _seismic_probability(activity, danger)
            survival_probability *= (1.0 - p)
            strong_p = p * 0.25 if activity >= 5 else 0.0
            strong_survival_probability *= (1.0 - strong_p)
            if activity > 0:
                expected_magnitudes.append(2.0 + activity * 0.6 + 0.75)
        any_quake_probability = 1.0 - survival_probability
        strong_quake_probability = 1.0 - strong_survival_probability
        activity = int(region.get("seismic_activity", 0))
        region_forecasts.append({
            "region": name,
            "region_pl": _region_display(name, contract),
            "epistemic_status": EPISTEMIC_PREDICTION,
            "current": {field: int(region.get(field, 0)) for field in REGION_FIELDS + ("seismic_activity",)},
            "projected": projected_levels,
            "trends": trends,
            "seismic": {
                "is_seismic_region": activity > 0,
                "always_safe": name in set(contract["always_seismic_safe"]),
                "probability_any_quake": _round(any_quake_probability),
                "probability_strong_quake": _round(strong_quake_probability),
                "expected_magnitude": _round(sum(expected_magnitudes) / len(expected_magnitudes), 2) if expected_magnitudes else 0.0,
                "risk_level": _risk_level(any_quake_probability, activity),
                "rule": "prognoza nie tworzy sejsmiki w regionach bezpiecznych",
            },
        })

    current_metrics = calculate_metrics(state.get("species", []), state.get("regions", []))
    final_metrics = variant["points"][-1]["metrics"] if variant["points"] else current_metrics
    weather_probs = _weather_probabilities(
        current_date.month,
        final_metrics["avg_neon_level"],
        final_metrics["avg_magic_level"],
        final_metrics["avg_vegetation"],
        (state.get("event") or {}).get("title"),
    )
    dominant_weather = max(weather_probs, key=weather_probs.get)
    weather_days = []
    for offset in range(horizon_days):
        day = current_date + timedelta(days=offset)
        probs = _weather_probabilities(
            day.month,
            final_metrics["avg_neon_level"],
            final_metrics["avg_magic_level"],
            final_metrics["avg_vegetation"],
            (state.get("event") or {}).get("title") if offset == 0 else None,
        )
        weather_days.append({
            "date": day.isoformat(),
            "probabilities": probs,
            "dominant_weather": max(probs, key=probs.get),
            "epistemic_status": EPISTEMIC_PREDICTION,
        })
    temperature_trends = []
    for region in state.get("regions", []):
        projected = final_by_region.get(region["region"], region)
        current_temp = _temperature_estimate(region, current_date.month, weather_probs)
        projected_temp = _temperature_estimate(projected, current_date.month, weather_probs)
        temperature_trends.append({
            "region": region["region"],
            "region_pl": _region_display(region["region"], contract),
            "temperature_current_c": current_temp,
            "temperature_projected_c": projected_temp,
            "delta_c": _round(projected_temp - current_temp, 2),
        })

    migrations = _migration_forecast(state, projection, contract)
    seismic_sorted = sorted(
        region_forecasts,
        key=lambda r: r["seismic"]["probability_any_quake"],
        reverse=True,
    )
    return {
        "ok": True,
        "model": MODEL_NAME,
        "definition": MODEL_DEFINITION,
        "ring": "B_prospective",
        "epistemic_status": EPISTEMIC_PREDICTION,
        "simulation_only": True,
        "world_mutated": False,
        "current_t": projection["current_t"],
        "horizon_generations": horizon,
        "horizon_days": horizon_days,
        "recommended_variant": projection["recommended_variant"],
        "scenario_probabilities": projection["scenario_probabilities"],
        "scenario_temperature": projection.get("scenario_temperature"),
        "entropy": projection.get("entropy"),
        "qpy_control": projection.get("qpy_control"),
        "atto_execution": projection.get("atto_execution"),
        "projection_summary": projection_summary(projection),
        "regions": region_forecasts,
        "highest_seismic_risk": [
            {
                "region": r["region"],
                "region_pl": r["region_pl"],
                "probability_any_quake": r["seismic"]["probability_any_quake"],
                "probability_strong_quake": r["seismic"]["probability_strong_quake"],
                "risk_level": r["seismic"]["risk_level"],
            }
            for r in seismic_sorted[:5]
        ],
        "species_migrations": migrations,
        "weather": {
            "probabilities": weather_probs,
            "dominant_weather": dominant_weather,
            "days": weather_days,
            "temperature_trends": temperature_trends,
            "basis": "pora roku z czasu rzeczywistego, poziomy regionów z projekcji oraz wydarzenie NEON-a",
        },
        "uncertainty": {
            "avg_projection_uncertainty": variant["avg_uncertainty"],
            "note": "Prognoza jest scenariuszem w zmiennej czasu t; decyzje graczy i rzadkie wydarzenia mogą zmienić trajektorię.",
        },
    }


def _fate_path(morality, contract):
    if morality >= contract["fate_pure_threshold"]:
        return "Pure"
    if morality <= contract["fate_guilty_threshold"]:
        return "Guilty"
    return "Neutral"


def _market_multiplier(morality):
    return _round(_clamp(1.0 - morality * 0.0025, 0.8, 1.35))


def _aggression_multiplier(morality):
    return _round(_clamp(1.0 - morality * 0.004, 0.6, 1.5))


def _fate_quest(path):
    quests = {
        "Pure": {"quest_id": "Fate_Pure_Guardian", "title": "Strażnik czystych"},
        "Guilty": {"quest_id": "Fate_Guilty_Redemption", "title": "Droga odkupienia"},
        "Neutral": {"quest_id": "Fate_Neutral_Path", "title": "Ścieżka losu"},
    }
    return dict(quests[path])


def _apply_deed_region_effect(state, deed, region):
    if not region:
        return None
    for item in state.get("regions", []):
        if item.get("region") != region:
            continue
        before = copy.deepcopy(item)
        if deed in {"DestroyedProperty", "HarmedSurvivor", "StoleResource", "LootedRuins"}:
            item["danger"] = _clamp(int(item["danger"]) + 1, 0, 10)
        if deed == "DestroyedProperty":
            item["vegetation"] = _clamp(int(item["vegetation"]) - 1, 0, 10)
            item["neon_level"] = _clamp(int(item["neon_level"]) - 1, 0, 10)
        if deed in {"HelpedSurvivor", "SavedLife", "RescuedFromRubble", "CompletedQuest"}:
            item["danger"] = _clamp(int(item["danger"]) - 1, 0, 10)
        if deed == "OfferedToNeon":
            item["magic_level"] = _clamp(int(item["magic_level"]) + 1, 0, 10)
        if deed == "DefiledNeonCore":
            item["magic_level"] = _clamp(int(item["magic_level"]) + 1, 0, 10)
            item["neon_level"] = _clamp(int(item["neon_level"]) + 1, 0, 10)
            item["danger"] = _clamp(int(item["danger"]) + 2, 0, 10)
        if deed == "LootedRuins":
            item["magic_level"] = _clamp(int(item["magic_level"]) + 1, 0, 10)
        return {"region": region, "before": before, "after": copy.deepcopy(item)}
    return None


def simulate_deed(state, player, deed, region=None, generations=5,
                  current_morality=None, contract=None, current_date=None,
                  entropy_modulation=True, qpy_control=True, execution_mode="atto"):
    """Symuluje konsekwencje czynu w czasie; nie rejestruje czynu i nie mutuje świata."""
    contract = _contract(contract)
    current_date = _date_value(current_date)
    if deed not in contract["deed_weights"]:
        raise ValueError(f"Nieznany czyn: {deed}")
    player_record = (state.get("players") or {}).get(player, {})
    morality_before = float(current_morality if current_morality is not None else player_record.get("morality", 0.0))
    weight = float(contract["deed_weights"][deed])
    morality_after = _round(_clamp(
        morality_before + weight,
        contract["morality_min"],
        contract["morality_max"],
    ))
    path_before = _fate_path(morality_before, contract)
    path_after = _fate_path(morality_after, contract)

    input_signals = {"deed": {"player": player, "deed": deed, "region": region, "morality": morality_before}}
    baseline = project_variants(
        state, generations=generations, contract=contract, current_date=current_date,
        entropy_modulation=entropy_modulation, qpy_control=qpy_control,
        execution_mode=execution_mode, input_signals=input_signals)
    deed_state = copy.deepcopy(state)
    region_effect = _apply_deed_region_effect(deed_state, deed, region)
    deed_projection = project_variants(
        deed_state, generations=generations, contract=contract, current_date=current_date,
        entropy_modulation=entropy_modulation, qpy_control=qpy_control,
        execution_mode=execution_mode, input_signals=input_signals)

    def recommended_variant(projection):
        index = projection["recommended_variant"]["index"]
        return next(v for v in projection["variants"] if v["index"] == index)

    baseline_variant = recommended_variant(baseline)
    deed_variant = recommended_variant(deed_projection)
    baseline_final = baseline_variant["points"][-1]["metrics"] if baseline_variant["points"] else {}
    deed_final = deed_variant["points"][-1]["metrics"] if deed_variant["points"] else {}
    risk_delta = _round(deed_variant["max_risk"] - baseline_variant["max_risk"])
    score_delta = _round(deed_variant["decision_score"] - baseline_variant["decision_score"])

    if deed == "DefiledNeonCore" or path_after == "Guilty" and path_before != "Guilty":
        recommendation = "intervene_with_redemption"
        recommendation_pl = "NEON powinien zareagować zadaniem odkupienia i ostrzeżeniem."
    elif weight < 0 and (risk_delta > 0.08 or morality_after <= contract["fate_guilty_threshold"]):
        recommendation = "warn_player"
        recommendation_pl = "NEON powinien ostrzec gracza: projekcja pokazuje wzrost ryzyka losu."
    elif weight > 0:
        recommendation = "reinforce"
        recommendation_pl = "NEON powinien wzmocnić czyn komunikatem i zadaniem zgodnym ze ścieżką losu."
    else:
        recommendation = "observe"
        recommendation_pl = "NEON powinien obserwować dalsze wybory gracza."

    horizon = deed_projection["horizon_generations"]
    if path_after == "Pure":
        projected_morality = _clamp(morality_after + horizon * 1.5, contract["morality_min"], contract["morality_max"])
    elif path_after == "Guilty":
        projected_morality = _clamp(morality_after + horizon * 2.0, contract["morality_min"], contract["morality_max"])
    else:
        projected_morality = morality_after

    return {
        "ok": True,
        "model": MODEL_NAME,
        "definition": MODEL_DEFINITION,
        "ring": "B_prospective",
        "epistemic_status": EPISTEMIC_SIMULATION,
        "simulation_only": True,
        "world_mutated": False,
        "deed_registered": False,
        "player": player,
        "deed": deed,
        "region": region,
        "region_pl": _region_display(region, contract) if region else None,
        "deed_weight": weight,
        "morality_before": _round(morality_before),
        "morality_after": morality_after,
        "fate_path_before": path_before,
        "fate_path_after": path_after,
        "path_changed": path_before != path_after,
        "market_price_multiplier_before": _market_multiplier(morality_before),
        "market_price_multiplier_after": _market_multiplier(morality_after),
        "creature_aggression_multiplier_before": _aggression_multiplier(morality_before),
        "creature_aggression_multiplier_after": _aggression_multiplier(morality_after),
        "fate_quest": _fate_quest(path_after),
        "projected_morality_if_fate_quest_followed": _round(projected_morality),
        "region_effect": region_effect,
        "baseline_projection": projection_summary(baseline),
        "deed_projection": projection_summary(deed_projection),
        "entropy": deed_projection.get("entropy"),
        "qpy_control": deed_projection.get("qpy_control"),
        "atto_execution": deed_projection.get("atto_execution"),
        "delta": {
            "decision_score": score_delta,
            "max_risk": risk_delta,
            "terminal_risk": _round(deed_variant["terminal_risk"] - baseline_variant["terminal_risk"]),
            "avg_danger": _round(deed_final.get("avg_danger", 0) - baseline_final.get("avg_danger", 0)),
            "seismic_home_risk": _round(deed_final.get("seismic_home_risk", 0) - baseline_final.get("seismic_home_risk", 0)),
            "min_fitness": _round(deed_final.get("min_fitness", 0) - baseline_final.get("min_fitness", 0)),
        },
        "neon_recommendation": recommendation,
        "neon_recommendation_pl": recommendation_pl,
        "uncertainty_note": (
            "Symulacja pokazuje scenariusz konsekwencji w zmiennej czasu t. "
            "Nie rejestruje czynu; rzeczywista decyzja NEON-a następuje po POST /deed."
        ),
    }


def project_emergent_pressure(state, projection=None, horizon_generations=5, entropy_modulation=True):
    """Projekcja presji łańcuchów emergentnych na horyzoncie Pierścienia B."""
    emergent = state.get("emergent") if isinstance(state.get("emergent"), dict) else {}
    chains = [c for c in emergent.get("active_chains", []) if isinstance(c, dict)]
    entropy_signal = None
    decay = 0.82
    sustain = 0.22
    intensity_modifier = 0.0
    if entropy_modulation:
        try:
            from ..core.entropy import entropy_signal_for_emergent

            entropy_signal = entropy_signal_for_emergent(state)
            decay = _clamp(0.82 + float(entropy_signal.get("decay_modifier", 0.0)), 0.5, 0.98)
            sustain = _clamp(0.22 + float(entropy_signal.get("sustain_modifier", 0.0)), 0.05, 0.6)
            intensity_modifier = float(entropy_signal.get("intensity_modifier", 0.0))
        except Exception:
            entropy_signal = None
    projected = []
    for chain in chains:
        intensity = float(chain.get("intensity", 0.0))
        trajectory = []
        value = intensity
        for step in range(1, int(horizon_generations) + 1):
            value = _round(_clamp(value * decay + intensity * 0.45 * 0.4 + intensity_modifier * 0.1, 0.0, 1.0))
            trajectory.append({
                "t_offset": step,
                "generation": int(state.get("generation", 0)) + step,
                "atto_slot": int((step - 1) * ATTO_SLOTS_PER_GENERATION + 256),
                "intensity": value,
                "active": value >= sustain,
                "epistemic_status": EPISTEMIC_PREDICTION,
            })
        projected.append({
            "chain_id": chain.get("id"),
            "rule_id": chain.get("rule_id"),
            "scope": copy.deepcopy(chain.get("scope")),
            "intensity_now": _round(intensity),
            "trajectory": trajectory,
        })
    return {
        "ok": True,
        "ring": "B_prospective",
        "horizon_generations": int(horizon_generations),
        "active_chains": len(chains),
        "projected_chains": projected,
        "entropy": entropy_signal,
        "effective_decay": _round(decay),
        "effective_sustain": _round(sustain),
        "atto_execution": {
            "mode": "atto",
            "events": len(chains) * int(horizon_generations),
            "slots_per_generation": ATTO_SLOTS_PER_GENERATION,
            "note": "trajektorie łańcuchów są zdarzeniami atto na horyzoncie Pierścienia B",
        },
        "basis": "histereza warstwy emergentnej sterowana entropią: zanik i próg aktywności wynikają z równowagi porządku i chaosu",
        "epistemic_status": EPISTEMIC_PREDICTION,
    }


class Prediction:
    """Obiektowy Pierścień B: projekcje, prognozy i symulacje czynów."""

    def __init__(self, state, contract=None):
        self.state = state
        self.contract = _contract(contract)

    def project(self, generations=5, variant_indices=None, current_date=None,
                entropy_modulation=True, qpy_control=True, execution_mode="atto", input_signals=None):
        return project_variants(
            self.state, generations=generations, variant_indices=variant_indices,
            contract=self.contract, current_date=current_date,
            entropy_modulation=entropy_modulation, qpy_control=qpy_control,
            execution_mode=execution_mode, input_signals=input_signals)

    def forecast(self, horizon_generations=5, horizon_days=7, current_date=None,
                 entropy_modulation=True, qpy_control=True, execution_mode="atto", input_signals=None):
        return forecast(
            self.state, horizon_generations=horizon_generations,
            horizon_days=horizon_days, contract=self.contract, current_date=current_date,
            entropy_modulation=entropy_modulation, qpy_control=qpy_control,
            execution_mode=execution_mode, input_signals=input_signals)

    def simulate_deed(self, player, deed, region=None, generations=5, current_morality=None, current_date=None,
                      entropy_modulation=True, qpy_control=True, execution_mode="atto"):
        return simulate_deed(
            self.state, player, deed, region=region, generations=generations,
            current_morality=current_morality, contract=self.contract, current_date=current_date,
            entropy_modulation=entropy_modulation, qpy_control=qpy_control,
            execution_mode=execution_mode)


__all__ = [
    "EVENT_POOL", "TRAIT_POOL", "NEW_SPECIES_POOL", "MONTH_BASE_TEMPERATURE",
    "REGION_TEMPERATURE_CORRECTION", "project_variants", "forecast",
    "simulate_deed", "species_region_affinity", "project_emergent_pressure",
    "Prediction",
]
