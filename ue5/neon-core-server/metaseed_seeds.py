#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
METASeedy — rdzenny seed NEON-a i świata oraz populacja seedów potomnych.

Decyzja Wiktora (2026-12-13): „Metaseedy stwórz i seed meta rdzenny
neona i świata — on się uczy, a świat autonomicznie ewoluuje".

Model:
- Rdzenny seed (core seed): jeden nadrzędny seed-genom NEON-a i świata.
  Zawiera parametry rdzenia: reguły emergencji (progi łańcuchów),
  budżet i cel entropii, parametry ewolucji gatunków (skale mutacji,
  hamulec lidera, strażnik niszy), wagi METASeed, próg pewności SCI
  oraz parametry projekcji Q-BRAIN 4D. Seed jest wersjonowany
  pokoleniami; historia rdzenia pozwala cofnąć seed (rollback).
- METASeedy: populacja seedów potomnych. NEON tworzy warianty rdzenia
  (mutacje parametrów), testuje je w symulacji (projekcja gatunków na
  horyzoncie Q-BRAIN + prognoza emergencji na kopii stanu), a SCI
  weryfikuje twierdzenie o każdym wariancie. Najlepszy wariant, który
  przetrwa krytykę SCI i pobije rdzeń, wygrywa selekcję i staje się
  nowym rdzeniem — seed ewoluuje.
- Uczenie: fitness świata (różnorodność zdarzeń, stabilność gatunków,
  trafność predykcji z księgi odpowiedzialności, aktywność graczy,
  równowaga entropii) jest mierzony co ewolucję; NEON porównuje
  prognozę z rzeczywistością i dostraja parametry rdzenia małymi,
  ograniczonymi korektami zapisywanymi w dzienniku uczenia.
- Autonomia: pętla seedów jest spięta z cyklem ewolucji świata
  (POST /evolve) — świat ewoluuje sam. Admin Marcus może wymusić
  mutację/selekcję, cofnąć seed do poprzedniej generacji albo
  zamrozić ewolucję seeda (endpointy /metaseed/seeds/*).
- Odpowiedzialność: każda mutacja przyjęta do rdzenia, selekcja,
  rollback i zamrożenie rejestrują decyzję `metaseed_seed` w księdze
  Algorithmic Responsibility z przesłankami (SCI + symulacja).

Granice uczciwości: to obliczeniowy system ewolucji parametrów gry —
algorytm genetyczny na parametrach NEON-a. „Uczenie" oznacza jawne
dostrajanie parametrów na podstawie mierzalnego fitness świata; nie
jest to świadomość ani AGI.
"""

from __future__ import annotations

import copy
import hashlib
import json
import math
import random
from datetime import datetime, timezone

import emergent
import metaseed
import responsibility
import sci

SEEDS_VERSION = "1.0"
SEEDS_DEFINITION = (
    "METASeedy: rdzenny seed-genom NEON-a i świata ewoluuje przez populację "
    "seedów potomnych — mutacja, symulacja Q-BRAIN, weryfikacja SCI, selekcja. "
    "Seed uczy się na mierzalnym fitness świata, a świat ewoluuje autonomicznie."
)

MAX_POPULATION = 12
MAX_HISTORY = 40
MAX_LEARNING_LOG = 120
SELECTION_MARGIN = 0.005

# Specyfikacja genomu: nazwa -> (domyślna, min, max, czy całkowita, opis PL)
GENOME_SPEC = {
    "emergent_chain_threshold": (0.35, 0.20, 0.60, False,
                                 "próg wyłonienia łańcucha emergentnego"),
    "emergent_chain_sustain": (0.22, 0.10, 0.45, False,
                               "próg podtrzymania łańcucha (histereza)"),
    "emergent_chain_decay": (0.82, 0.60, 0.95, False,
                             "zanikanie intensywności łańcucha bez sygnałów"),
    "emergent_max_new_chains": (8, 2, 12, True,
                                "maks. nowych łańcuchów na ewaluację emergencji"),
    "entropy_budget": (0.5, 0.0, 1.0, False,
                       "budżet sztucznej entropii NEON-a (nowość i eksploracja)"),
    "entropy_target": (0.5, 0.2, 0.8, False,
                       "docelowa entropia świata (równowaga porządku i chaosu)"),
    "mutation_scale_gentle": (0.04, 0.01, 0.10, False,
                              "skala mutacji wariantu łagodnego ewolucji gatunków"),
    "mutation_scale_balanced": (0.09, 0.03, 0.20, False,
                                "skala mutacji wariantu zrównoważonego"),
    "mutation_scale_bold": (0.18, 0.08, 0.35, False,
                            "skala mutacji wariantu odważnego"),
    "leader_brake": (0.45, 0.20, 0.90, False,
                     "hamulec lidera: mnożnik dodatniego dryfu lidera fitness"),
    "niche_guard_bonus": (0.015, 0.0, 0.06, False,
                          "bonus strażnika niszy dla słabych gatunków"),
    "seismic_caution": (0.5, 0.0, 1.0, False,
                        "waga METASeed: ostrożność wobec regionów sejsmicznych"),
    "story_adaptivity": (0.5, 0.0, 1.0, False,
                         "waga METASeed: dostrajanie fabuły do czynów graczy"),
    "evolution_boldness": (0.5, 0.0, 1.0, False,
                           "waga METASeed: skłonność do odważnych wariantów"),
    "reputation_trust": (0.5, 0.0, 1.0, False,
                         "waga METASeed: ufność wobec plotki względem świadków"),
    "sci_confidence_threshold": (0.6, 0.4, 0.85, False,
                                 "próg pewności SCI dla twierdzeń używanych w decyzjach"),
    "qbrain_projection_horizon": (5, 3, 10, True,
                                  "horyzont projekcji Q-BRAIN 4D (pokolenia)"),
    "qbrain_risk_threshold": (0.7, 0.4, 0.95, False,
                              "próg ryzyka Q-BRAIN odrzucający warianty ewolucji"),
}

FITNESS_WEIGHTS = {
    "diversity": 0.25,
    "stability": 0.30,
    "prediction_accuracy": 0.20,
    "player_activity": 0.15,
    "entropy_balance": 0.10,
}


def _now_iso():
    return datetime.now(timezone.utc).isoformat().replace("+00:00", "Z")


def _clamp(value, low, high):
    return max(low, min(high, value))


def _round(value, digits=4):
    return round(float(value), digits)


# ---------------------------------------------------------------------------
# Genom rdzennego seeda
# ---------------------------------------------------------------------------

def default_genome(state):
    """Genom startowy: wartości domyślne + bieżące wagi METASeed."""
    genome = {}
    for name, (default, _lo, _hi, is_int, _desc) in GENOME_SPEC.items():
        genome[name] = int(default) if is_int else float(default)
    weights = (state.get("metaseed") or {}).get("weights") or {}
    for name in ("seismic_caution", "story_adaptivity",
                 "evolution_boldness", "reputation_trust"):
        if name in weights:
            genome[name] = _clamp_genome_value(name, weights[name])
    return genome


def _clamp_genome_value(name, value):
    _default, low, high, is_int, _desc = GENOME_SPEC[name]
    try:
        numeric = float(value)
    except (TypeError, ValueError):
        numeric = float(_default)
    numeric = _clamp(numeric, low, high)
    return int(round(numeric)) if is_int else _round(numeric)


def normalize_genome(genome):
    """Uzupełnia brakujące geny i przycina wartości do granic specyfikacji."""
    genome = genome if isinstance(genome, dict) else {}
    normalized = {}
    for name, (default, _lo, _hi, _is_int, _desc) in GENOME_SPEC.items():
        normalized[name] = _clamp_genome_value(name, genome.get(name, default))
    return normalized


def genome_hash(genome):
    canonical = json.dumps(genome, sort_keys=True, ensure_ascii=False)
    return hashlib.sha256(canonical.encode("utf-8")).hexdigest()[:12]


def apply_genome(state, genome):
    """Stosuje genom rdzenia: synchronizuje wagi METASeed z genami wag."""
    ms = metaseed.ensure_metaseed_state(state)
    for name in ("seismic_caution", "story_adaptivity",
                 "evolution_boldness", "reputation_trust"):
        ms["weights"][name] = _round(_clamp(float(genome[name]), 0.0, 1.0))
    return ms["weights"]


# ---------------------------------------------------------------------------
# Stan seedów
# ---------------------------------------------------------------------------

def ensure_seeds_state(state):
    """Tworzy/uzupełnia gałąź stanu METASeedów (idempotentnie)."""
    seeds = state.get("metaseed_seeds")
    if not isinstance(seeds, dict):
        seeds = {}
        state["metaseed_seeds"] = seeds
    seeds.setdefault("version", SEEDS_VERSION)
    seeds.setdefault("definition", SEEDS_DEFINITION)
    seeds.setdefault("created_at", _now_iso())
    seeds.setdefault("frozen", False)
    seeds.setdefault("population", [])
    seeds.setdefault("history", [])
    seeds.setdefault("learning_log", [])
    seeds.setdefault("evolution_count", 0)
    seeds.setdefault("next_seq", 1)
    seeds.setdefault("last_evolution", None)
    seeds.setdefault("last_world_fitness", None)
    seeds.setdefault("predicted_world_fitness", None)
    if not isinstance(seeds.get("core"), dict):
        genome = default_genome(state)
        fitness = world_fitness(state, genome)
        seeds["core"] = {
            "id": "CORE-G0",
            "generation": 0,
            "genome": genome,
            "genome_hash": genome_hash(genome),
            "fitness": fitness["total"],
            "fitness_components": fitness["components"],
            "parent_id": None,
            "origin": "initial",
            "created_at": _now_iso(),
            "decision_id": None,
        }
        apply_genome(state, genome)
        seeds["last_world_fitness"] = fitness
    else:
        seeds["core"]["genome"] = normalize_genome(seeds["core"].get("genome"))
        seeds["core"]["genome_hash"] = genome_hash(seeds["core"]["genome"])
    return seeds


def core_genome(state):
    """Genom bieżącego rdzenia (do użycia przez emergencję i ewolucję)."""
    seeds = state.get("metaseed_seeds")
    if isinstance(seeds, dict) and isinstance(seeds.get("core"), dict):
        return normalize_genome(seeds["core"].get("genome"))
    return normalize_genome({})


# ---------------------------------------------------------------------------
# Fitness świata (miara uczenia seeda)
# ---------------------------------------------------------------------------

def _shannon_entropy(counts):
    total = sum(counts)
    if total <= 0:
        return 0.0
    entropy = 0.0
    for count in counts:
        if count > 0:
            p = count / total
            entropy -= p * math.log2(p)
    max_entropy = math.log2(len(counts)) if len(counts) > 1 else 1.0
    return _clamp(entropy / max_entropy, 0.0, 1.0) if max_entropy > 0 else 0.0


def world_entropy(state):
    """Entropia świata 0..1: różnorodność łańcuchów i rozkład fitness gatunków."""
    em = state.get("emergent") or {}
    rule_counts = {}
    for chain in em.get("active_chains", []):
        rule_counts[chain.get("rule_id")] = rule_counts.get(chain.get("rule_id"), 0) + 1
    chain_entropy = _shannon_entropy(list(rule_counts.values())) if rule_counts else 0.0
    buckets = [0, 0, 0, 0]
    for species in state.get("species") or []:
        fitness = float(species.get("fitness", 1.0))
        index = 0 if fitness < 0.8 else (1 if fitness < 1.0 else (2 if fitness < 1.2 else 3))
        buckets[index] += 1
    species_entropy = _shannon_entropy(buckets)
    return _round(0.5 * chain_entropy + 0.5 * species_entropy)


def world_fitness(state, genome=None):
    """Mierzalny fitness świata — funkcja celu uczenia seeda."""
    genome = normalize_genome(genome) if genome else core_genome(state)
    em = state.get("emergent") or {}
    active_rules = {c.get("rule_id") for c in em.get("active_chains", [])}
    trait_count = len({t for s in state.get("species") or [] for t in (s.get("traits") or [])})
    diversity = _clamp(0.7 * (len(active_rules) / 10.0) + 0.3 * min(trait_count, 12) / 12.0, 0.0, 1.0)

    species = state.get("species") or []
    if species:
        fitness_values = [float(s.get("fitness", 1.0)) for s in species]
        min_fitness = min(fitness_values)
        mean_fitness = sum(fitness_values) / len(fitness_values)
        variance = sum((v - mean_fitness) ** 2 for v in fitness_values) / len(fitness_values)
        stability = _clamp(0.6 * _clamp(min_fitness / 1.2, 0.0, 1.0)
                           + 0.4 * _clamp(1.0 - variance * 2.0, 0.0, 1.0), 0.0, 1.0)
    else:
        stability = 0.5

    prediction_accuracy = 0.5
    try:
        audit = responsibility.audit_view(state).get("audit") or {}
        mae = audit.get("projection_mae")
        if mae is None:
            mae = audit.get("mae")
        if mae is not None:
            prediction_accuracy = _clamp(1.0 / (1.0 + float(mae)), 0.0, 1.0)
    except Exception:
        prediction_accuracy = 0.5

    deeds_recent = len((state.get("deed_history") or [])[-20:])
    players = len(state.get("players") or {})
    player_activity = _clamp(0.6 * (deeds_recent / 20.0) + 0.4 * min(players, 5) / 5.0, 0.0, 1.0)

    entropy = world_entropy(state)
    entropy_balance = _clamp(1.0 - abs(entropy - float(genome["entropy_target"])), 0.0, 1.0)

    components = {
        "diversity": _round(diversity),
        "stability": _round(stability),
        "prediction_accuracy": _round(prediction_accuracy),
        "player_activity": _round(player_activity),
        "entropy_balance": _round(entropy_balance),
        "entropy": entropy,
    }
    total = sum(FITNESS_WEIGHTS[name] * components[name] for name in FITNESS_WEIGHTS)
    return {"total": _round(total), "components": components,
            "generation": state.get("generation", 0), "measured_at": _now_iso()}


# ---------------------------------------------------------------------------
# Symulacja kandydującego seeda (projekcja Q-BRAIN + prognoza emergencji)
# ---------------------------------------------------------------------------

def _simulate_species(state, genome, rng):
    """Projekcja fitness gatunków na horyzoncie Q-BRAIN dla genomu kandydata."""
    horizon = int(genome["qbrain_projection_horizon"])
    boldness = float(genome["evolution_boldness"])
    scale = (float(genome["mutation_scale_balanced"]) * (1.0 - boldness)
             + float(genome["mutation_scale_bold"]) * boldness)
    brake = float(genome["leader_brake"])
    niche_bonus = float(genome["niche_guard_bonus"])
    projected = []
    for species in state.get("species") or []:
        fitness = float(species.get("fitness", 1.0))
        for _step in range(horizon):
            drift = rng.uniform(-scale, scale)
            if fitness > 1.3 and drift > 0:
                drift *= brake
            if fitness < 0.7:
                drift = max(drift, -0.01) + niche_bonus
            fitness = _clamp(fitness + drift, 0.3, 1.8)
        projected.append(fitness)
    if not projected:
        return {"stability": 0.5, "min_fitness": None, "mean_fitness": None}
    min_fitness = min(projected)
    mean_fitness = sum(projected) / len(projected)
    variance = sum((v - mean_fitness) ** 2 for v in projected) / len(projected)
    stability = _clamp(0.6 * _clamp(min_fitness / 1.2, 0.0, 1.0)
                       + 0.4 * _clamp(1.0 - variance * 2.0, 0.0, 1.0), 0.0, 1.0)
    return {"stability": _round(stability), "min_fitness": _round(min_fitness),
            "mean_fitness": _round(mean_fitness), "horizon_generations": horizon,
            "effective_mutation_scale": _round(scale)}


def _simulate_emergence(state, genome):
    """Prognoza emergencji na kopii stanu z progami genomu kandydata."""
    simulated = copy.deepcopy(state)
    ensure_seeds_state(simulated)
    simulated["metaseed_seeds"]["core"]["genome"] = normalize_genome(genome)
    try:
        forecast = emergent.forecast_emergent(
            simulated, horizon_generations=int(genome["qbrain_projection_horizon"]))
    except Exception:
        return {"diversity": 0.0, "emerging_candidates": 0, "active_chains": 0}
    emerging = forecast.get("emerging_candidates") or []
    active = forecast.get("active_chains") or []
    rules = {c.get("rule_id") for c in emerging} | {c.get("rule_id") for c in active}
    probability_mass = sum(float(c.get("emergence_probability", 0.0)) for c in emerging)
    diversity = _clamp(0.6 * (len(rules) / 10.0) + 0.4 * _clamp(probability_mass / 4.0, 0.0, 1.0), 0.0, 1.0)
    return {"diversity": _round(diversity), "emerging_candidates": len(emerging),
            "active_chains": len(active), "distinct_rules": len(rules)}


def simulate_candidate(state, genome, qbrain_projection=None):
    """Przewidywany fitness świata dla genomu kandydata (symulacja, nie fakt)."""
    genome = normalize_genome(genome)
    rng = random.Random(int(genome_hash(genome), 16) % (2 ** 31))
    species_sim = _simulate_species(state, genome, rng)
    emergence_sim = _simulate_emergence(state, genome)
    actual = world_fitness(state, genome)

    prediction = actual["components"]["prediction_accuracy"]
    if qbrain_projection:
        rec = qbrain_projection.get("recommended_variant") or {}
        uncertainty = rec.get("avg_uncertainty")
        if uncertainty is not None:
            prediction = _clamp(1.0 - float(uncertainty), 0.0, 1.0)
    prediction = _clamp(
        prediction + (float(genome["sci_confidence_threshold"]) - 0.6) * 0.15
        - max(0.0, float(genome["qbrain_risk_threshold"]) - 0.7) * 0.1, 0.0, 1.0)

    activity = _clamp(actual["components"]["player_activity"]
                      * (0.7 + 0.6 * float(genome["story_adaptivity"])), 0.0, 1.0)
    entropy_now = actual["components"]["entropy"]
    entropy_pred = _clamp(entropy_now + (float(genome["entropy_budget"]) - 0.5) * 0.2, 0.0, 1.0)
    entropy_balance = _clamp(1.0 - abs(entropy_pred - float(genome["entropy_target"])), 0.0, 1.0)

    components = {
        "diversity": emergence_sim["diversity"],
        "stability": species_sim["stability"],
        "prediction_accuracy": _round(prediction),
        "player_activity": _round(activity),
        "entropy_balance": _round(entropy_balance),
        "entropy": _round(entropy_pred),
    }
    total = sum(FITNESS_WEIGHTS[name] * components[name] for name in FITNESS_WEIGHTS)
    return {
        "fitness": _round(total),
        "components": components,
        "species_simulation": species_sim,
        "emergence_simulation": emergence_sim,
        "actual_world_fitness": actual["total"],
        "note": "Symulacja obliczeniowa (projekcja Q-BRAIN + prognoza emergencji); "
                "wynik jest prognozą, nie faktem zaobserwowanym.",
    }


# ---------------------------------------------------------------------------
# Mutacja i populacja METASeedów
# ---------------------------------------------------------------------------

def mutate_genome(genome, rng, strength=1.0):
    """Mutacja genomu: losowe, ograniczone zmiany wybranych genów."""
    genome = normalize_genome(genome)
    mutated = dict(genome)
    changes = []
    for name, (_default, low, high, is_int, _desc) in GENOME_SPEC.items():
        if rng.random() < 0.45:
            span = (high - low) * 0.12 * strength
            delta = rng.uniform(-span, span)
            new_value = _clamp_genome_value(name, float(genome[name]) + delta)
            if new_value != genome[name]:
                mutated[name] = new_value
                changes.append({"gene": name, "from": genome[name], "to": new_value})
    if not changes:  # mutacja musi coś zmienić
        name = rng.choice(list(GENOME_SPEC.keys()))
        _d, low, high, _i, _desc = GENOME_SPEC[name]
        mutated[name] = _clamp_genome_value(
            name, float(genome[name]) + rng.uniform(-1, 1) * (high - low) * 0.08 * strength)
        changes.append({"gene": name, "from": genome[name], "to": mutated[name]})
    return normalize_genome(mutated), changes


def _random_genome(rng):
    genome = {}
    for name, (_default, low, high, is_int, _desc) in GENOME_SPEC.items():
        value = rng.uniform(low, high)
        genome[name] = int(round(value)) if is_int else _round(value)
    return normalize_genome(genome)


def _sci_verify_candidate(state, candidate, contract=None):
    """SCI weryfikuje twierdzenie o kandydacie METASeed."""
    payload = {
        "kind": "metaseed_seed",
        "text": (f"METASeed {candidate['id']} poprawi fitness świata "
                 f"do {candidate['simulated_fitness']:.3f} po selekcji."),
        "subject": candidate["id"],
        "predicate": "metaseed_seed_improves_world_fitness",
        "parameters": {
            "seed_id": candidate["id"],
            "claimed_fitness": candidate["simulated_fitness"],
            "core_fitness": candidate["core_fitness_at_test"],
        },
        "source": "metaseed_seeds",
    }
    try:
        result = sci.verify_claim(state, payload=payload, contract=contract)
    except Exception:
        return {"verdict": "inconclusive", "status": "hypothesis", "claim_id": None,
                "confidence": 0.3, "summary": "Weryfikacja SCI niedostępna w tej symulacji."}
    if not result.get("ok"):
        return {"verdict": "inconclusive", "status": "hypothesis", "claim_id": None,
                "confidence": 0.3, "summary": result.get("error", "Brak weryfikacji SCI.")}
    claim = result.get("claim") or {}
    verification = result.get("verification") or {}
    return {
        "verdict": verification.get("verdict"),
        "status": claim.get("status"),
        "claim_id": claim.get("id"),
        "confidence": claim.get("confidence"),
        "summary": verification.get("summary"),
        "self_criticism_sentence": result.get("self_criticism_sentence"),
    }


def _register_seed_decision(state, title, description, source, premises, expected_effects):
    actor = "Marcus" if source == "admin_command" else "NEON"
    return responsibility.register_decision(
        state, "metaseed_seed", title, description,
        source=source, actor=actor, premises=premises,
        expected_effects=expected_effects, horizon_generations=1)


def _learning_nudges(state, seeds, actual_fitness):
    """Uczenie rdzenia: małe korekty genów na podstawie słabych składowych fitness."""
    genome = dict(seeds["core"]["genome"])
    components = actual_fitness["components"]
    nudges = []

    def nudge(gene, delta, reason):
        old = genome[gene]
        new = _clamp_genome_value(gene, float(old) + delta)
        if new != old:
            genome[gene] = new
            nudges.append({"gene": gene, "from": old, "to": new, "reason": reason,
                           "generation": state.get("generation", 0), "at": _now_iso()})

    if components["diversity"] < 0.35:
        nudge("entropy_budget", 0.03,
              "niska różnorodność zdarzeń: NEON zwiększa budżet sztucznej entropii")
        nudge("emergent_chain_threshold", -0.01,
              "niska różnorodność zdarzeń: łatwiejsze wyłanianie łańcuchów emergentnych")
    if components["stability"] < 0.35:
        nudge("mutation_scale_bold", -0.01,
              "niska stabilność gatunków: łagodniejsze mutacje odważne")
        nudge("leader_brake", -0.02,
              "niska stabilność gatunków: silniejszy hamulec lidera fitness")
    if components["prediction_accuracy"] < 0.4:
        nudge("sci_confidence_threshold", 0.02,
              "niska trafność predykcji: wyższy próg pewności twierdzeń SCI")
    if components["entropy_balance"] < 0.6:
        direction = 1 if components["entropy"] < genome["entropy_target"] else -1
        nudge("entropy_budget", 0.02 * direction,
              "entropia świata odbiega od celu: korekta budżetu entropii")

    if nudges:
        seeds["core"]["genome"] = normalize_genome(genome)
        seeds["core"]["genome_hash"] = genome_hash(seeds["core"]["genome"])
        apply_genome(state, seeds["core"]["genome"])
        seeds["learning_log"].extend(nudges)
        seeds["learning_log"] = seeds["learning_log"][-MAX_LEARNING_LOG:]
    return nudges


# ---------------------------------------------------------------------------
# Ewolucja seedów: mutacja -> symulacja -> SCI -> selekcja -> uczenie
# ---------------------------------------------------------------------------

def evolve_seeds(state, population_size=6, force=False, source="neon_autonomous",
                 qbrain_projection=None, contract=None):
    """Jeden cykl ewolucji METASeedów. Zwraca raport selekcji."""
    seeds = ensure_seeds_state(state)
    if seeds["frozen"] and not force:
        return {"ok": False, "frozen": True,
                "error": "Ewolucja seeda jest zamrożona przez admina; "
                         "użyj force=true albo odmroź seed (POST /metaseed/seeds/freeze).",
                "core": copy.deepcopy(seeds["core"])}
    population_size = max(2, min(int(population_size or 6), MAX_POPULATION))
    generation = state.get("generation", 0)
    actual = world_fitness(state, seeds["core"]["genome"])
    seeds["core"]["fitness"] = actual["total"]
    seeds["core"]["fitness_components"] = actual["components"]
    seeds["last_world_fitness"] = actual
    core_fitness = actual["total"]

    rng = random.Random((generation + 1) * 7919 + int(seeds["next_seq"]) * 104729)
    core_genome_now = seeds["core"]["genome"]
    candidates = []

    def add_candidate(genome, origin, changes):
        seq = int(seeds["next_seq"])
        seeds["next_seq"] = seq + 1
        candidate = {
            "id": f"SEED-{seq:04d}",
            "genome": normalize_genome(genome),
            "genome_hash": genome_hash(genome),
            "parent_id": seeds["core"]["id"],
            "origin": origin,
            "mutations": changes,
            "born_generation": generation,
            "core_fitness_at_test": core_fitness,
            "status": "candidate",
        }
        simulation = simulate_candidate(state, candidate["genome"], qbrain_projection)
        candidate["simulated_fitness"] = simulation["fitness"]
        candidate["simulated_components"] = simulation["components"]
        candidate["simulation"] = simulation
        candidates.append(candidate)
        return candidate

    add_candidate(core_genome_now, "elite_core_clone", [])
    strengths = [0.6, 1.0, 1.4, 0.8, 1.2, 1.8]
    for index in range(population_size - 2):
        mutated, changes = mutate_genome(core_genome_now, rng, strength=strengths[index % len(strengths)])
        add_candidate(mutated, "mutation", changes)
    add_candidate(_random_genome(rng), "random_immigrant", [{"gene": "*", "from": None, "to": "losowy genom"}])

    # Populacja trafia do stanu przed weryfikacją: SCI sprawdza twierdzenia
    # o kandydatach na zapisanej symulacji populacji METASeedów.
    seeds["population"] = candidates
    for candidate in candidates:
        candidate["sci"] = _sci_verify_candidate(state, candidate, contract=contract)

    eligible = [c for c in candidates
                if c["origin"] != "elite_core_clone"
                and (c["sci"] or {}).get("verdict") != "refuted"]
    eligible.sort(key=lambda c: -c["simulated_fitness"])
    winner = eligible[0] if eligible else None

    selection = None
    decision = None
    if winner and winner["simulated_fitness"] > core_fitness + SELECTION_MARGIN:
        previous_core = copy.deepcopy(seeds["core"])
        seeds["history"].append(previous_core)
        seeds["history"] = seeds["history"][-MAX_HISTORY:]
        new_generation = int(previous_core["generation"]) + 1
        seeds["core"] = {
            "id": f"CORE-G{new_generation}",
            "generation": new_generation,
            "genome": winner["genome"],
            "genome_hash": winner["genome_hash"],
            "fitness": winner["simulated_fitness"],
            "fitness_components": winner["simulated_components"],
            "parent_id": previous_core["id"],
            "origin": f"selection:{winner['id']}",
            "created_at": _now_iso(),
            "decision_id": None,
        }
        winner["status"] = "selected"
        apply_genome(state, winner["genome"])
        decision = _register_seed_decision(
            state,
            f"Selekcja METASeed: {winner['id']} staje się rdzeniem CORE-G{new_generation}",
            (f"Populacja {len(candidates)} METASeedów; zwycięzca {winner['id']} "
             f"({winner['origin']}) z symulowanym fitness {winner['simulated_fitness']:.3f} "
             f"wobec rdzenia {core_fitness:.3f}. Mutacje: "
             + ", ".join(f"{m['gene']} {m['from']}->{m['to']}" for m in winner["mutations"][:6])
             + "."),
            source,
            premises={
                "sci_claims": [{
                    "claim": f"METASeed {winner['id']} poprawi fitness świata.",
                    "status": (winner["sci"] or {}).get("status"),
                    "confidence": (winner["sci"] or {}).get("confidence"),
                    "evidence": [(winner["sci"] or {}).get("summary")],
                    "sci_claim_id": (winner["sci"] or {}).get("claim_id"),
                }],
                "qbrain_projection": {
                    "species_simulation": winner["simulation"]["species_simulation"],
                    "emergence_simulation": winner["simulation"]["emergence_simulation"],
                },
                "data_refs": [f"seed:{winner['id']}", f"core_generation:{new_generation}",
                              f"genome_hash:{winner['genome_hash']}"],
            },
            expected_effects=[{
                "metric": "generation:world",
                "expected_delta": 1,
                "tolerance": 2,
            }],
        )
        seeds["core"]["decision_id"] = decision["id"]
        selection = {
            "winner_id": winner["id"],
            "new_core_id": seeds["core"]["id"],
            "new_core_generation": new_generation,
            "previous_core_id": previous_core["id"],
            "core_fitness_before": core_fitness,
            "simulated_fitness": winner["simulated_fitness"],
            "decision_id": decision["id"],
        }
        seeds["predicted_world_fitness"] = winner["simulated_fitness"]
    else:
        for candidate in candidates:
            if candidate["origin"] != "elite_core_clone":
                candidate["status"] = "rejected"
        selection = {
            "winner_id": None,
            "reason": ("Żaden METASeed nie pobił rdzenia o margines selekcji "
                       f"({SELECTION_MARGIN}) przy weryfikacji SCI; rdzeń zostaje."),
            "core_fitness_before": core_fitness,
            "best_candidate_fitness": eligible[0]["simulated_fitness"] if eligible else None,
        }
        if force:
            decision = _register_seed_decision(
                state,
                "Wymuszona ewolucja METASeedów bez selekcji",
                selection["reason"],
                source,
                premises={"data_refs": [f"generation:{generation}"],
                          "sci_claims": []},
                expected_effects=[],
            )
            selection["decision_id"] = decision["id"]

    for candidate in candidates:
        if candidate["status"] == "candidate":
            candidate["status"] = "rejected"
    seeds["population"] = candidates
    seeds["evolution_count"] = int(seeds.get("evolution_count", 0)) + 1

    # Uczenie: porównaj prognozę poprzedniego rdzenia z rzeczywistością i dostrajaj.
    nudges = _learning_nudges(state, seeds, actual)
    refreshed = world_fitness(state, seeds["core"]["genome"])
    seeds["core"]["fitness"] = refreshed["total"]
    seeds["core"]["fitness_components"] = refreshed["components"]
    seeds["last_world_fitness"] = refreshed

    report = {
        "ok": True,
        "service": "metaseed_seeds",
        "generation": generation,
        "evolution_count": seeds["evolution_count"],
        "frozen": seeds["frozen"],
        "world_fitness_before": actual,
        "world_fitness_after": refreshed,
        "population": [
            {k: c[k] for k in ("id", "origin", "status", "simulated_fitness",
                               "simulated_components", "mutations", "genome_hash")}
            | {"sci": c["sci"]}
            for c in candidates
        ],
        "selection": selection,
        "core": copy.deepcopy(seeds["core"]),
        "learning_nudges": nudges,
        "decision_id": decision["id"] if decision else None,
        "at": _now_iso(),
    }
    seeds["last_evolution"] = {
        "generation": generation,
        "at": report["at"],
        "selection": selection,
        "learning_nudges": len(nudges),
        "world_fitness": refreshed["total"],
    }
    return report


def autonomous_step(state, qbrain_projection=None, contract=None):
    """Krok autonomicznej ewolucji seeda spięty z cyklem ewolucji świata."""
    seeds = ensure_seeds_state(state)
    if seeds["frozen"]:
        return {"ok": True, "skipped": "frozen", "core_id": seeds["core"]["id"],
                "core_generation": seeds["core"]["generation"]}
    return evolve_seeds(state, population_size=5, force=False,
                        source="neon_autonomous",
                        qbrain_projection=qbrain_projection, contract=contract)


# ---------------------------------------------------------------------------
# Kontrola admina: rollback i zamrożenie
# ---------------------------------------------------------------------------

def rollback_seed(state, generation=None, source="admin_command"):
    """Cofa rdzenny seed do poprzedniej (lub wskazanej) generacji z historii."""
    seeds = ensure_seeds_state(state)
    history = seeds.get("history") or []
    if not history:
        return {"ok": False, "error": "Brak wcześniejszych generacji rdzenia w historii seeda."}
    target = None
    if generation is not None:
        try:
            wanted = int(generation)
        except (TypeError, ValueError):
            return {"ok": False, "error": "Pole 'generation' musi być liczbą całkowitą."}
        if wanted < 0:  # -1 = poprzednia generacja rdzenia
            wanted = None
    if generation is not None and wanted is not None:
        target = next((h for h in reversed(history) if int(h.get("generation", -1)) == wanted), None)
        if target is None:
            return {"ok": False,
                    "error": f"Generacja rdzenia {wanted} nie istnieje w historii "
                             f"(dostępne: {[h.get('generation') for h in history]})."}
    else:
        target = history[-1]
    current = copy.deepcopy(seeds["core"])
    seeds["history"].append(current)
    seeds["history"] = seeds["history"][-MAX_HISTORY:]
    new_generation = max(int(h.get("generation", 0)) for h in seeds["history"]) + 1
    seeds["core"] = {
        "id": f"CORE-G{new_generation}",
        "generation": new_generation,
        "genome": normalize_genome(target["genome"]),
        "genome_hash": genome_hash(target["genome"]),
        "fitness": target.get("fitness"),
        "fitness_components": target.get("fitness_components"),
        "parent_id": target["id"],
        "origin": f"rollback:{target['id']}",
        "created_at": _now_iso(),
        "decision_id": None,
    }
    apply_genome(state, seeds["core"]["genome"])
    decision = _register_seed_decision(
        state,
        f"Rollback rdzennego seeda do {target['id']} (nowy rdzeń CORE-G{new_generation})",
        (f"Admin cofnął seed z {current['id']} do genomu {target['id']} "
         f"(generacja {target.get('generation')}). Poprzedni rdzeń zachowany w historii."),
        source,
        premises={"data_refs": [f"rollback_from:{current['id']}", f"rollback_to:{target['id']}"],
                  "sci_claims": []},
        expected_effects=[],
    )
    seeds["core"]["decision_id"] = decision["id"]
    refreshed = world_fitness(state, seeds["core"]["genome"])
    seeds["core"]["fitness"] = refreshed["total"]
    seeds["core"]["fitness_components"] = refreshed["components"]
    seeds["last_world_fitness"] = refreshed
    return {"ok": True, "service": "metaseed_seeds",
            "rolled_back_from": current["id"], "rolled_back_to": target["id"],
            "core": copy.deepcopy(seeds["core"]), "decision_id": decision["id"],
            "world_fitness": refreshed}


def freeze_seed(state, frozen=True, source="admin_command"):
    """Zamraża lub odmraża autonomiczną ewolucję seeda."""
    seeds = ensure_seeds_state(state)
    seeds["frozen"] = bool(frozen)
    decision = _register_seed_decision(
        state,
        "Zamrożenie ewolucji rdzennego seeda" if frozen else "Odmrożenie ewolucji rdzennego seeda",
        ("Admin zamroził ewolucję seeda: rdzeń i populacja METASeedów nie zmieniają się "
         "autonomicznie do odmrożenia." if frozen else
         "Admin odmroził ewolucję seeda: NEON znów ewoluuje seed autonomicznie "
         "w cyklu ewolucji świata."),
        source,
        premises={"data_refs": [f"core:{seeds['core']['id']}"], "sci_claims": []},
        expected_effects=[],
    )
    return {"ok": True, "service": "metaseed_seeds", "frozen": seeds["frozen"],
            "core": copy.deepcopy(seeds["core"]), "decision_id": decision["id"]}


# ---------------------------------------------------------------------------
# Widoki
# ---------------------------------------------------------------------------

def genome_spec_view():
    return {name: {"default": default, "min": low, "max": high,
                   "integer": is_int, "description": desc}
            for name, (default, low, high, is_int, desc) in GENOME_SPEC.items()}


def seeds_view(state):
    seeds = ensure_seeds_state(state)
    return {
        "ok": True,
        "service": "metaseed_seeds",
        "model": "METASeedy — rdzenny seed NEON-a i świata",
        "version": seeds["version"],
        "definition": seeds["definition"],
        "generation": state.get("generation", 0),
        "frozen": seeds["frozen"],
        "core": copy.deepcopy(seeds["core"]),
        "population": copy.deepcopy(seeds["population"]),
        "history_generations": [h.get("generation") for h in seeds["history"]],
        "history": copy.deepcopy(seeds["history"]),
        "evolution_count": seeds["evolution_count"],
        "last_evolution": seeds["last_evolution"],
        "last_world_fitness": seeds["last_world_fitness"],
        "predicted_world_fitness": seeds["predicted_world_fitness"],
        "learning_log": seeds["learning_log"][-20:],
        "genome_spec": genome_spec_view(),
        "fitness_weights": FITNESS_WEIGHTS,
        "endpoints": [
            "GET /metaseed/seeds",
            "POST /metaseed/seeds/evolve",
            "POST /metaseed/seeds/rollback",
            "POST /metaseed/seeds/freeze",
        ],
    }


def seeds_summary(state):
    seeds = ensure_seeds_state(state)
    core = seeds["core"]
    return {
        "model": "METASeedy",
        "version": seeds["version"],
        "core_id": core["id"],
        "core_generation": core["generation"],
        "core_fitness": core.get("fitness"),
        "frozen": seeds["frozen"],
        "population_size": len(seeds["population"]),
        "evolution_count": seeds["evolution_count"],
        "world_fitness": (seeds.get("last_world_fitness") or {}).get("total"),
        "endpoints": ["GET /metaseed/seeds", "POST /metaseed/seeds/evolve",
                      "POST /metaseed/seeds/rollback", "POST /metaseed/seeds/freeze"],
    }


def admin_text(state):
    seeds = ensure_seeds_state(state)
    core = seeds["core"]
    fitness = seeds.get("last_world_fitness") or world_fitness(state, core["genome"])
    components = fitness["components"]
    genome = core["genome"]
    population_lines = []
    for candidate in seeds["population"][:6]:
        sci_info = candidate.get("sci") or {}
        population_lines.append(
            f"{candidate['id']} ({candidate['origin']}, {candidate['status']}): "
            f"fitness symulowany {candidate.get('simulated_fitness')}, "
            f"SCI {sci_info.get('verdict') or sci_info.get('status')}")
    last = seeds.get("last_evolution") or {}
    selection = last.get("selection") or {}
    lines = [
        f"METASeedy — rdzenny seed NEON-a i świata: {core['id']} "
        f"(generacja rdzenia {core['generation']}, hash {core['genome_hash']}), "
        f"ewolucja {'ZAMROŻONA' if seeds['frozen'] else 'aktywna (autonomiczna)'}.",
        f"Fitness świata: {fitness['total']:.3f} (różnorodność {components['diversity']:.2f}, "
        f"stabilność {components['stability']:.2f}, trafność predykcji "
        f"{components['prediction_accuracy']:.2f}, aktywność graczy "
        f"{components['player_activity']:.2f}, równowaga entropii "
        f"{components['entropy_balance']:.2f}; entropia {components['entropy']:.2f}).",
        f"Genom rdzenia: próg emergencji {genome['emergent_chain_threshold']}, "
        f"budżet entropii {genome['entropy_budget']}, mutacje "
        f"{genome['mutation_scale_gentle']}/{genome['mutation_scale_balanced']}/"
        f"{genome['mutation_scale_bold']}, próg SCI {genome['sci_confidence_threshold']}, "
        f"horyzont Q-BRAIN {genome['qbrain_projection_horizon']}.",
        f"Populacja METASeedów: {len(seeds['population'])} kandydatów, "
        f"cykli ewolucji seeda: {seeds['evolution_count']}, "
        f"generacje w historii: {[h.get('generation') for h in seeds['history']]}.",
    ]
    if population_lines:
        lines.append("Kandydaci: " + "; ".join(population_lines) + ".")
    if selection.get("winner_id"):
        lines.append(f"Ostatnia selekcja: {selection['winner_id']} stał się rdzeniem "
                     f"{selection.get('new_core_id')} (decyzja {selection.get('decision_id')}).")
    elif selection:
        lines.append(f"Ostatnia selekcja: bez zwycięzcy — {selection.get('reason')}")
    if seeds["learning_log"]:
        last_nudge = seeds["learning_log"][-1]
        lines.append(f"Ostatnia korekta uczenia: {last_nudge['gene']} "
                     f"{last_nudge['from']}->{last_nudge['to']} ({last_nudge['reason']}).")
    lines.append("Komendy: „seed ewolucja” (mutacja i selekcja), „seed cofnij” "
                 "(rollback rdzenia), „seed zamroź” / „seed odmroź”.")
    return "\n".join(lines)
