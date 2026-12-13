"""METASeed — architektura poznawcza NEON-a (cyfrowy mózg świata Last Neon).

Definicja Wiktora: „METASeed — sztuczny system poznawczy. Projekt
architektury cyfrowego mózgu obejmującego percepcję, pamięć, uczenie,
rozumowanie, planowanie, model świata i refleksję."

METASeed nie zastępuje modułów NEON-a — orkiestruje je w jeden cykl
poznawczy:

    percepcja -> model świata -> rozumowanie -> planowanie
    -> działanie -> refleksja -> uczenie -> (kolejny cykl)

Warstwy i moduły:
- Percepcja: zdarzenia świata (czyny graczy, wstrząsy, pogoda, stworzenia)
  trafiają do bufora percepcji jako obserwacje.
- Pamięć: epizodyczna (zdarzenia z czasem Q-BRAIN), semantyczna (fakty
  o regionach/graczach/gatunkach), proceduralna (programy QPY SPATIAL).
- Uczenie: korekty wag decyzji i algorytmów po refleksji; ewolucja
  gatunków jako uczenie świata.
- Rozumowanie: wnioski przyczynowe (czyn -> konsekwencje), ocena moralna,
  rozumowanie przestrzenne (pola QPY).
- Planowanie: cele NEON-a i plan pokolenia z projekcji Q-BRAIN 4D.
- Model świata: Q-BRAIN 4D (przestrzeń 3D + czas jako zmienna obliczeniowa).
- Refleksja: Self-Critical Intelligence — twierdzenia planu przechodzą
  krytykę, weryfikację dowodów i poprawki (moduł sci, jeśli obecny;
  w przeciwnym razie wbudowany minimalny cykl SCI).

Granice uczciwości: METASeed jest architekturą systemu poznawczego gry.
Nie jest twierdzeniem o świadomości ani AGI; „rozumowanie" i „refleksja"
oznaczają tu jawne procedury obliczeniowe na danych świata gry.
"""

from __future__ import annotations

import copy
import json
from datetime import datetime, timezone

try:  # Moduł SCI może powstawać równolegle; METASeed działa też bez niego.
    import sci as _sci_module
except Exception:  # pragma: no cover - zależność opcjonalna
    _sci_module = None

METASEED_VERSION = "1.0"
MAX_EPISODIC = 200
MAX_CYCLES = 60
MAX_CLAIMS = 120

LAYER_NAMES = (
    "perception",
    "memory",
    "learning",
    "reasoning",
    "planning",
    "world_model",
    "reflection",
)


def _now_iso():
    return datetime.now(timezone.utc).isoformat().replace("+00:00", "Z")


def _clamp(value, low, high):
    return max(low, min(high, value))


def _round(value, digits=4):
    return round(float(value), digits)


# ---------------------------------------------------------------------------
# Stan METASeed
# ---------------------------------------------------------------------------

def ensure_metaseed_state(state):
    """Tworzy/uzupełnia gałąź stanu METASeed (idempotentnie)."""
    ms = state.setdefault("metaseed", {})
    ms.setdefault("version", METASEED_VERSION)
    ms.setdefault("created_at", _now_iso())
    ms.setdefault("cycle_count", 0)
    ms.setdefault("perception_buffer", [])
    ms.setdefault("episodic_memory", [])
    ms.setdefault("semantic_memory", {"regions": {}, "players": {}, "species": {}})
    ms.setdefault("weights", {
        "seismic_caution": 0.5,      # ostrożność wobec regionów sejsmicznych
        "story_adaptivity": 0.5,     # siła dostrajania fabuły do czynów
        "evolution_boldness": 0.5,   # skłonność do odważnych wariantów
        "reputation_trust": 0.5,     # ufność wobec plotki vs świadków
    })
    ms.setdefault("plan", None)
    ms.setdefault("claims", [])
    ms.setdefault("error_log", [])
    ms.setdefault("cycle_log", [])
    ms.setdefault("last_cycle", None)
    return ms


# ---------------------------------------------------------------------------
# Warstwa 1: Percepcja
# ---------------------------------------------------------------------------

def perceive(state, observations=None):
    """Zbiera obserwacje świata do bufora percepcji.

    Obserwacje jawne (z payloadu cyklu) mają pierwszeństwo; dodatkowo
    METASeed „widzi" najnowsze zdarzenia zapisane w stanie świata:
    ostatni czyn, ostatni wstrząs i wydarzenie dnia.
    """
    ms = ensure_metaseed_state(state)
    batch = []
    if observations:
        for obs in observations:
            if isinstance(obs, dict) and obs.get("kind"):
                batch.append({
                    "kind": str(obs["kind"]),
                    "region": obs.get("region"),
                    "player": obs.get("player"),
                    "detail": obs.get("detail") or {},
                    "observed_at": obs.get("observed_at") or _now_iso(),
                    "source": "explicit",
                })
    deeds = state.get("deed_history") or []
    if deeds:
        last = deeds[-1]
        batch.append({
            "kind": "deed",
            "region": last.get("region"),
            "player": last.get("player"),
            "detail": {"deed": last.get("deed"),
                       "weight": last.get("weight", last.get("deed_weight"))},
            "observed_at": last.get("timestamp") or _now_iso(),
            "source": "deed_history",
        })
    quake = state.get("last_earthquake")
    if quake:
        batch.append({
            "kind": "earthquake",
            "region": quake.get("region"),
            "player": None,
            "detail": {"magnitude": quake.get("magnitude")},
            "observed_at": quake.get("timestamp") or _now_iso(),
            "source": "last_earthquake",
        })
    event = state.get("event") or {}
    if event.get("title"):
        batch.append({
            "kind": "world_event",
            "region": event.get("region"),
            "player": None,
            "detail": {"title": event.get("title")},
            "observed_at": _now_iso(),
            "source": "event",
        })
    # Deduplikacja: ta sama obserwacja jawna i z historii stanu to jeden sygnał.
    def _signature(obs):
        detail = obs.get("detail") or {}
        return (obs["kind"], obs.get("region"), obs.get("player"),
                detail.get("deed"), detail.get("magnitude"), detail.get("title"))

    seen = {_signature(o) for o in ms["perception_buffer"]}
    fresh = []
    for obs in batch:
        key = _signature(obs)
        if key not in seen:
            fresh.append(obs)
            seen.add(key)
    ms["perception_buffer"].extend(fresh)
    ms["perception_buffer"] = ms["perception_buffer"][-MAX_EPISODIC:]
    return fresh


# ---------------------------------------------------------------------------
# Warstwa 2: Pamięć
# ---------------------------------------------------------------------------

def memorize(state, fresh_observations):
    """Zapisuje obserwacje do pamięci epizodycznej i aktualizuje semantyczną."""
    ms = ensure_metaseed_state(state)
    generation = state.get("generation", 0)
    for obs in fresh_observations:
        ms["episodic_memory"].append({
            "generation": generation,
            "kind": obs["kind"],
            "region": obs.get("region"),
            "player": obs.get("player"),
            "detail": copy.deepcopy(obs.get("detail") or {}),
            "observed_at": obs.get("observed_at"),
            "source": obs.get("source"),
        })
    ms["episodic_memory"] = ms["episodic_memory"][-MAX_EPISODIC:]

    semantic = ms["semantic_memory"]
    for region in state.get("regions") or []:
        name = region.get("name") or region.get("region")
        if not name:
            continue
        entry = semantic["regions"].setdefault(name, {"observations": 0})
        entry.update({
            "neon_level": region.get("neon_level"),
            "magic_level": region.get("magic_level"),
            "danger_level": region.get("danger_level", region.get("danger")),
            "vegetation_level": region.get("vegetation_level", region.get("vegetation")),
            "seismic_activity": region.get("seismic_activity", 0),
            "generation_seen": generation,
        })
        entry["observations"] = entry.get("observations", 0) + sum(
            1 for o in fresh_observations if o.get("region") == name)
    for player_name, player in (state.get("players") or {}).items():
        entry = semantic["players"].setdefault(player_name, {"deeds_seen": 0})
        entry["morality"] = player.get("morality")
        entry["fate_path"] = player.get("fate_path")
        entry["deeds_seen"] = entry.get("deeds_seen", 0) + sum(
            1 for o in fresh_observations
            if o.get("kind") == "deed" and o.get("player") == player_name)
    for species in state.get("species") or []:
        name = species.get("name")
        if name:
            semantic["species"][name] = {
                "fitness": species.get("fitness"),
                "traits": species.get("traits") or [],
                "generation_seen": generation,
            }
    return {
        "episodic_total": len(ms["episodic_memory"]),
        "semantic_regions": len(semantic["regions"]),
        "semantic_players": len(semantic["players"]),
        "semantic_species": len(semantic["species"]),
    }


# ---------------------------------------------------------------------------
# Warstwa 6: Model świata (Q-BRAIN 4D) — budowany przed rozumowaniem
# ---------------------------------------------------------------------------

def world_model(state, qbrain_forecast=None, qbrain_projection=None):
    """Bieżący model świata: regiony, gatunki, gracze + prognozy Q-BRAIN."""
    regions = state.get("regions") or []

    def _rname(region):
        return region.get("region") or region.get("name")

    seismic = [_rname(r) for r in regions if (r.get("seismic_activity") or 0) > 0]
    danger_sorted = sorted(
        regions, key=lambda r: -(r.get("danger_level", r.get("danger")) or 0))
    model = {
        "generation": state.get("generation", 0),
        "regions": len(regions),
        "seismic_regions": seismic,
        "most_dangerous_region": (_rname(danger_sorted[0]) if danger_sorted else None),
        "species": [{"name": s.get("name"), "fitness": s.get("fitness")}
                    for s in state.get("species") or []],
        "players": {name: {"morality": p.get("morality"), "fate_path": p.get("fate_path")}
                    for name, p in (state.get("players") or {}).items()},
        "event": (state.get("event") or {}).get("title"),
        "qbrain_forecast_available": qbrain_forecast is not None,
        "qbrain_projection_available": qbrain_projection is not None,
    }
    if qbrain_projection:
        rec = qbrain_projection.get("recommended_variant")
        if isinstance(rec, dict):
            model["recommended_variant"] = rec.get("name") or rec.get("label")
            model["recommended_variant_index"] = rec.get("index")
        else:
            model["recommended_variant"] = rec
    return model


# ---------------------------------------------------------------------------
# Warstwa 4: Rozumowanie
# ---------------------------------------------------------------------------

def reason(state, fresh_observations, model, reputation_views=None, qpy_evaluation=None):
    """Wnioski przyczynowe NEON-a z obserwacji i modelu świata."""
    ms = ensure_metaseed_state(state)
    conclusions = []
    weights = ms["weights"]

    for obs in fresh_observations:
        if obs["kind"] == "deed" and obs.get("player"):
            weight = (obs.get("detail") or {}).get("weight")
            path = None
            if reputation_views and obs["player"] in reputation_views:
                path = reputation_views[obs["player"]].get("fate_path")
            direction = "czysty" if (weight or 0) > 0 else ("winny" if (weight or 0) < 0 else "neutralny")
            conclusions.append({
                "subject": obs["player"],
                "claim": f"Czyn gracza {obs['player']} przesuwa jego los w stronę: {direction}.",
                "basis": {"deed_weight": weight, "fate_path": path, "region": obs.get("region")},
                "confidence": 0.8 if weight is not None else 0.4,
            })
        elif obs["kind"] == "earthquake" and obs.get("region"):
            magnitude = (obs.get("detail") or {}).get("magnitude") or 0
            conclusions.append({
                "subject": obs["region"],
                "claim": f"Region {obs['region']} po wstrząsie {magnitude}: rośnie magia szczelin, "
                         f"spada roślinność, potrzebne zadania ratunkowe.",
                "basis": {"magnitude": magnitude, "seismic_caution": weights["seismic_caution"]},
                "confidence": 0.85,
            })

    semantic_regions = ms["semantic_memory"]["regions"]
    for name, entry in semantic_regions.items():
        danger = entry.get("danger_level") or 0
        seismic = entry.get("seismic_activity") or 0
        if danger >= 5:
            conclusions.append({
                "subject": name,
                "claim": f"Region {name} jest niebezpieczny (zagrożenie {danger}/10) — "
                         f"stworzenia i wydarzenia będą tam agresywniejsze.",
                "basis": {"danger_level": danger, "seismic_activity": seismic},
                "confidence": 0.7,
            })
        if seismic >= 5:
            conclusions.append({
                "subject": name,
                "claim": f"Region {name} ma wysoką aktywność sejsmiczną ({seismic}/10) — "
                         f"silny wstrząs jest możliwy; domy wymagają wzmocnień.",
                "basis": {"seismic_activity": seismic},
                "confidence": 0.75,
            })

    if qpy_evaluation:
        active = qpy_evaluation.get("active_commands") or qpy_evaluation.get("commands") or []
        if active:
            conclusions.append({
                "subject": "QPY SPATIAL",
                "claim": f"Program przestrzenny NEON-a aktywuje {len(active)} poleceń w bieżącej geometrii świata.",
                "basis": {"active_commands": len(active)},
                "confidence": 0.65,
            })

    if not conclusions:
        conclusions.append({
            "subject": "świat",
            "claim": "Świat jest w równowadze; brak silnych sygnałów wymagających interwencji.",
            "basis": {"generation": model.get("generation")},
            "confidence": 0.5,
        })
    # Deduplikacja identycznych twierdzeń (ten sam podmiot i treść).
    unique = []
    seen_claims = set()
    for conclusion in conclusions:
        key = (conclusion["subject"], conclusion["claim"])
        if key not in seen_claims:
            unique.append(conclusion)
            seen_claims.add(key)
    return unique


# ---------------------------------------------------------------------------
# Warstwa 5: Planowanie
# ---------------------------------------------------------------------------

def plan_generation(state, conclusions, model, qbrain_projection=None):
    """Plan pokolenia NEON-a: cele, wydarzenie, zadania — z projekcji Q-BRAIN."""
    ms = ensure_metaseed_state(state)
    generation = state.get("generation", 0)
    goals = ["utrzymać równowagę świata", "dostroić fabułę do czynów graczy"]
    actions = []

    recommended = None
    recommended_label = None
    if qbrain_projection:
        rec = qbrain_projection.get("recommended_variant")
        if isinstance(rec, dict):
            recommended = rec.get("index")
            recommended_label = rec.get("name") or rec.get("label")
        elif isinstance(rec, int):
            recommended = rec
    variant_names = {0: "łagodny", 1: "zrównoważony", 2: "odważny"}
    variant_label = recommended_label or variant_names.get(recommended, "zrównoważony (domyślny)")

    for conclusion in conclusions:
        claim = conclusion["claim"]
        if "wstrząsie" in claim or "sejsmiczną" in claim:
            actions.append({"type": "quest", "id": "Seismic_RescueSurvivors",
                            "region": conclusion["subject"],
                            "reason": "zadanie ratunkowe po wstrząsie"})
            goals.append(f"ochrona domów graczy w regionie {conclusion['subject']}")
        if "niebezpieczny" in claim:
            actions.append({"type": "event_watch", "region": conclusion["subject"],
                            "reason": "wysokie zagrożenie regionu"})
        if "los w stronę: winny" in claim:
            actions.append({"type": "fate_quest", "id": "Fate_Guilty_Redemption",
                            "player": conclusion["subject"],
                            "reason": "ścieżka odkupienia dla winnego gracza"})
        if "los w stronę: czysty" in claim:
            actions.append({"type": "fate_quest", "id": "Fate_Pure_Guardian",
                            "player": conclusion["subject"],
                            "reason": "zadanie zaufania dla czystego gracza"})

    plan = {
        "generation": generation,
        "created_at": _now_iso(),
        "goals": list(dict.fromkeys(goals)),
        "evolution_variant": variant_label,
        "evolution_variant_index": recommended if recommended is not None else 1,
        "actions": list({json.dumps(a, sort_keys=True, ensure_ascii=False): a
                         for a in actions}.values()),
        "based_on_conclusions": [c["claim"] for c in conclusions],
        "weights_snapshot": copy.deepcopy(ms["weights"]),
    }
    ms["plan"] = plan
    return plan


# ---------------------------------------------------------------------------
# Warstwa 7: Refleksja (Self-Critical Intelligence)
# ---------------------------------------------------------------------------

def _sci_critique_claim(state, claim_record):
    """Minimalny cykl SCI: krytyka + weryfikacja twierdzenia na danych."""
    claim = claim_record["claim"]
    basis = claim_record.get("basis") or {}
    critiques = []
    evidence_for = []
    evidence_against = []

    if claim_record.get("confidence", 0) >= 0.8 and not basis:
        critiques.append("Wysoka pewność bez jawnych dowodów w podstawie twierdzenia.")
    if "bezpieczny" in claim.lower() and "sejsm" not in claim.lower():
        seismic = basis.get("seismic_activity")
        if seismic:
            evidence_against.append(f"Region ma aktywność sejsmiczną {seismic}/10.")
            critiques.append("Twierdzenie o bezpieczeństwie pomija sejsmikę regionu.")
    if basis.get("seismic_activity") is not None:
        evidence_for.append(f"Dane regionu: aktywność sejsmiczna {basis['seismic_activity']}/10.")
    if basis.get("deed_weight") is not None:
        evidence_for.append(f"Zarejestrowany czyn o wadze {basis['deed_weight']} w historii NEON-a.")
    if basis.get("danger_level") is not None:
        evidence_for.append(f"Poziom zagrożenia regionu: {basis['danger_level']}/10.")
    if basis.get("magnitude") is not None:
        evidence_for.append(f"Zarejestrowany wstrząs o magnitudzie {basis['magnitude']}.")
    if not evidence_for and not evidence_against:
        critiques.append("Brak bezpośrednich dowodów w danych świata — twierdzenie pozostaje hipotezą.")

    confidence = claim_record.get("confidence", 0.5)
    if evidence_against:
        confidence = _clamp(confidence - 0.35, 0.05, 0.95)
        status = "corrected"
        corrected = claim + " (poprawka SCI: uwzględnij dowody przeciwne)"
    elif evidence_for and not critiques:
        confidence = _clamp(confidence + 0.1, 0.05, 0.95)
        status = "verified"
        corrected = None
    elif evidence_for:
        status = "verified_with_critique"
        corrected = None
    else:
        confidence = _clamp(confidence - 0.15, 0.05, 0.95)
        status = "hypothesis"
        corrected = None

    return {
        "critiques": critiques,
        "evidence_for": evidence_for,
        "evidence_against": evidence_against,
        "confidence_after": _round(confidence),
        "status": status,
        "corrected_claim": corrected,
    }


def reflect(state, conclusions, plan):
    """Refleksja SCI nad twierdzeniami rozumowania i planu."""
    ms = ensure_metaseed_state(state)
    if _sci_module is not None and hasattr(_sci_module, "run_sci_cycle"):
        result = _sci_module.run_sci_cycle(state, conclusions, plan)
        if isinstance(result, dict) and "claims" in result:
            ms["claims"].extend(result.get("claims") or [])
            ms["claims"] = ms["claims"][-MAX_CLAIMS:]
            reflection = {"engine": "sci"}
            reflection.update(result)
            reflection.setdefault("self_critique_sentence", result.get("self_criticism_sentence"))
            return reflection
        return {"engine": "sci", "result": result}

    records = []
    for conclusion in conclusions:
        record = {
            "claim": conclusion["claim"],
            "subject": conclusion["subject"],
            "basis": conclusion.get("basis") or {},
            "confidence": conclusion.get("confidence", 0.5),
            "generation": state.get("generation", 0),
            "created_at": _now_iso(),
        }
        verdict = _sci_critique_claim(state, record)
        record.update(verdict)
        records.append(record)
        if verdict["status"] == "corrected":
            ms["error_log"].append({
                "generation": state.get("generation", 0),
                "claim": record["claim"],
                "lesson": "Twierdzenie poprawione po dowodach przeciwnych: "
                          + "; ".join(verdict["evidence_against"]),
                "at": _now_iso(),
            })

    ms["claims"].extend(records)
    ms["claims"] = ms["claims"][-MAX_CLAIMS:]
    ms["error_log"] = ms["error_log"][-MAX_CLAIMS:]
    verified = sum(1 for r in records if r["status"].startswith("verified"))
    corrected = sum(1 for r in records if r["status"] == "corrected")
    hypotheses = sum(1 for r in records if r["status"] == "hypothesis")
    sentence = (
        f"Samokrytyka METASeed: zweryfikowałem {verified} twierdzeń, "
        f"poprawiłem {corrected}, a {hypotheses} zostawiłem jako hipotezy do sprawdzenia w czasie."
    )
    return {
        "engine": "metaseed_sci_fallback",
        "claims": records,
        "verified": verified,
        "corrected": corrected,
        "hypotheses": hypotheses,
        "self_critique_sentence": sentence,
    }


# ---------------------------------------------------------------------------
# Warstwa 3: Uczenie
# ---------------------------------------------------------------------------

def learn(state, reflection, conclusions):
    """Po refleksji: korekty wag decyzji i zapis lekcji."""
    ms = ensure_metaseed_state(state)
    weights = ms["weights"]
    adjustments = []

    corrected = reflection.get("corrected", 0) if isinstance(reflection, dict) else 0
    if corrected:
        old = weights["seismic_caution"]
        weights["seismic_caution"] = _round(_clamp(old + 0.05 * corrected, 0.0, 1.0))
        adjustments.append({
            "weight": "seismic_caution", "from": old, "to": weights["seismic_caution"],
            "reason": "poprawione twierdzenia SCI zwiększają ostrożność sejsmiczną",
        })

    guilty_signals = sum(1 for c in conclusions if "winny" in c["claim"])
    pure_signals = sum(1 for c in conclusions if "czysty" in c["claim"])
    if guilty_signals or pure_signals:
        old = weights["story_adaptivity"]
        delta = 0.03 * (guilty_signals + pure_signals)
        weights["story_adaptivity"] = _round(_clamp(old + delta, 0.0, 1.0))
        adjustments.append({
            "weight": "story_adaptivity", "from": old, "to": weights["story_adaptivity"],
            "reason": "silne sygnały losu graczy wzmacniają dostrajanie fabuły",
        })

    if not adjustments:
        adjustments.append({"weight": None, "reason": "brak korekt — wagi bez zmian w tym cyklu"})
    return {"weights": copy.deepcopy(weights), "adjustments": adjustments}


# ---------------------------------------------------------------------------
# Cykl poznawczy
# ---------------------------------------------------------------------------

def run_cognitive_cycle(state, observations=None, qbrain_forecast=None,
                        qbrain_projection=None, reputation_views=None,
                        qpy_evaluation=None):
    """Pełny cykl poznawczy METASeed. Zwraca raport warstw krok po kroku."""
    ms = ensure_metaseed_state(state)
    ms["cycle_count"] += 1
    cycle_id = ms["cycle_count"]

    fresh = perceive(state, observations)
    memory_report = memorize(state, fresh)
    model = world_model(state, qbrain_forecast, qbrain_projection)
    conclusions = reason(state, fresh, model, reputation_views, qpy_evaluation)
    plan = plan_generation(state, conclusions, model, qbrain_projection)
    reflection = reflect(state, conclusions, plan)
    learning = learn(state, reflection, conclusions)

    report = {
        "ok": True,
        "service": "metaseed",
        "cycle_id": cycle_id,
        "generation": state.get("generation", 0),
        "at": _now_iso(),
        "layers": {
            "perception": {"fresh_observations": fresh, "buffer_size": len(ms["perception_buffer"])},
            "memory": memory_report,
            "world_model": model,
            "reasoning": {"conclusions": conclusions},
            "planning": plan,
            "reflection": reflection,
            "learning": learning,
        },
        "action_summary": {
            "evolution_variant": plan["evolution_variant"],
            "planned_actions": plan["actions"],
            "note": "Działanie (ewolucja/wydarzenia/zadania) wykonują istniejące "
                    "endpointy rdzenia zgodnie z planem; cykl METASeed planuje i uczy się.",
        },
    }
    ms["last_cycle"] = {
        "cycle_id": cycle_id,
        "generation": report["generation"],
        "at": report["at"],
        "fresh_observations": len(fresh),
        "conclusions": len(conclusions),
        "planned_actions": len(plan["actions"]),
        "self_critique_sentence": reflection.get("self_critique_sentence"),
    }
    ms["cycle_log"].append(copy.deepcopy(ms["last_cycle"]))
    ms["cycle_log"] = ms["cycle_log"][-MAX_CYCLES:]
    return report


# ---------------------------------------------------------------------------
# Widoki dla endpointów
# ---------------------------------------------------------------------------

def state_view(state):
    ms = ensure_metaseed_state(state)
    return {
        "ok": True,
        "service": "metaseed",
        "version": ms["version"],
        "generation": state.get("generation", 0),
        "cycle_count": ms["cycle_count"],
        "layers": {
            "perception": {"buffer_size": len(ms["perception_buffer"])},
            "memory": {
                "episodic_total": len(ms["episodic_memory"]),
                "semantic_regions": len(ms["semantic_memory"]["regions"]),
                "semantic_players": len(ms["semantic_memory"]["players"]),
                "semantic_species": len(ms["semantic_memory"]["species"]),
            },
            "learning": {"weights": ms["weights"]},
            "reasoning": {"last_conclusions": (ms["plan"] or {}).get("based_on_conclusions", [])},
            "planning": {"has_plan": ms["plan"] is not None,
                         "evolution_variant": (ms["plan"] or {}).get("evolution_variant")},
            "world_model": world_model(state),
            "reflection": {
                "claims_total": len(ms["claims"]),
                "errors_total": len(ms["error_log"]),
                "sci_engine": "sci" if _sci_module is not None else "metaseed_sci_fallback",
            },
        },
        "last_cycle": ms["last_cycle"],
    }


def memory_view(state, limit=40):
    ms = ensure_metaseed_state(state)
    limit = max(1, min(int(limit or 40), MAX_EPISODIC))
    return {
        "ok": True,
        "service": "metaseed",
        "episodic_memory": ms["episodic_memory"][-limit:],
        "semantic_memory": ms["semantic_memory"],
        "procedural_memory": {
            "source": "QPY SPATIAL",
            "note": "Programy przestrzenne NEON-a (GET /qpy/program) są pamięcią proceduralną METASeed.",
        },
        "timeline_source": "Q-BRAIN 4D (GET /qbrain/timeline)",
    }


def plan_view(state):
    ms = ensure_metaseed_state(state)
    return {
        "ok": True,
        "service": "metaseed",
        "generation": state.get("generation", 0),
        "plan": ms["plan"],
        "weights": ms["weights"],
        "last_cycle": ms["last_cycle"],
    }
