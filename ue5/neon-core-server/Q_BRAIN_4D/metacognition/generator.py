#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Generator metapoznawczy Q-BRAIN 4D: twierdzenia z wyników modelu.

Generator zamienia wyniki kuli, pierścieni i sieci neuronów na jawne
twierdzenia z etykietami epistemicznymi. Twierdzenia o przyszłości są
hipotezami/predykcjami — generator nigdy nie oznacza projekcji jako faktu.
Twierdzenia zgodne z rodzajami SCI trafiają do rejestru Self-Critical
Intelligence, gdzie przechodzą krytykę i weryfikację przed decyzją.
"""

from __future__ import annotations

import copy

from ..core.coordinate_system import (
    EPISTEMIC_HYPOTHESIS,
    EPISTEMIC_PREDICTION,
    merge_contract as _contract,
    region_display as _region_display,
    round_value as _round,
)
from ..core.state_engine import ensure_qbrain_state

SCI_SUPPORTED_KINDS = {
    "region_safety", "region_danger", "species_migration", "species_leader",
    "species_niche", "species_fitness", "player_morality", "player_karma",
    "evolution_variant", "emergent_chain",
}


def _claim(text, kind, payload, confidence, evidence, epistemic_status=EPISTEMIC_HYPOTHESIS, source="Q-BRAIN generator"):
    payload = copy.deepcopy(payload or {})
    return {
        "text": text,
        "kind": kind,
        "payload": payload,
        "confidence": _round(max(0.05, min(0.95, float(confidence)))),
        "evidence": copy.deepcopy(evidence or []),
        "epistemic_status": epistemic_status,
        "source": source,
        "status": "hypothesis",
        "reasoning": payload.get("reasoning") or "Generator Q-BRAIN sformułował hipotezę z wyników modelu; hipoteza wymaga krytyki i weryfikacji dowodów przed działaniem.",
        "premises": copy.deepcopy(payload.get("premises") or evidence or []),
        "input_refs": copy.deepcopy(payload.get("input_refs") or []),
        "ring_context": copy.deepcopy(payload.get("ring_context") or {}),
        "action_gate": "pending_self_critical_cycle",
    }


class ClaimGenerator:
    """Generator twierdzeń metapoznawczych NEON-a."""

    def __init__(self, state, contract=None):
        self.state = state
        self.contract = _contract(contract)

    def from_projection(self, projection):
        claims = []
        generation = int((projection.get("current_t") or {}).get("generation", self.state.get("generation", 0)))
        probabilities = {p.get("index"): p.get("probability") for p in projection.get("scenario_probabilities", [])}
        recommended_index = (projection.get("recommended_variant") or {}).get("index")
        for variant in projection.get("variants", []):
            index = int(variant.get("index", 0))
            claims.append(_claim(
                f"Wariant {self.contract['variant_names'][index]} jest najlepszym wyborem ewolucji pokolenia {generation + 1}.",
                "evolution_variant",
                {"generation": generation + 1,
                 "parameters": {"variant_index": index, "generation": generation + 1,
                                "recommended": index == recommended_index},
                 "premises": [f"wynik decyzyjny Q-BRAIN: {variant.get('decision_score')}",
                              f"maksymalne ryzyko trajektorii: {variant.get('max_risk')}",
                              f"rekomendacja projekcji: {recommended_index}"],
                 "ring_context": {"ring": "B_prospective", "scenario_probability": probabilities.get(index)}},
                0.5,
                [
                    f"wynik decyzyjny Q-BRAIN: {variant.get('decision_score')}",
                    f"maksymalne ryzyko trajektorii: {variant.get('max_risk')}",
                    f"prawdopodobieństwo scenariusza Pierścienia B: {probabilities.get(index)}",
                ],
                EPISTEMIC_PREDICTION,
            ))
            if variant.get("rejected"):
                claims.append(_claim(
                    f"Wariant {self.contract['variant_names'][index]} przekracza próg bezpieczeństwa trajektorii {projection.get('horizon_generations')} pokoleń.",
                    "qbrain_trajectory_risk",
                    {"parameters": {"variant_index": index}},
                    0.7,
                    list(variant.get("risks", []))[:3],
                    EPISTEMIC_PREDICTION,
                ))
        return claims

    def from_forecast(self, forecast):
        claims = []
        for item in forecast.get("regions", []):
            seismic = item.get("seismic") or {}
            display = item.get("region_pl") or _region_display(item.get("region"), self.contract)
            if seismic.get("always_safe"):
                claims.append(_claim(
                    f"{display} jest bezpieczny dla domów.",
                    "region_safety",
                    {"region": item.get("region"), "parameters": {"asserted_safe": True}},
                    0.9,
                    ["region zawsze bezpieczny w kontrakcie Q-BRAIN", "prognoza nie tworzy sejsmiki w regionach bezpiecznych"],
                    EPISTEMIC_PREDICTION,
                ))
            elif float(seismic.get("probability_any_quake", 0)) >= 0.45:
                claims.append(_claim(
                    f"{display} nie jest w pełni bezpieczny dla domów w horyzoncie prognozy.",
                    "region_safety",
                    {"region": item.get("region"), "parameters": {"asserted_safe": False}},
                    0.65,
                    [f"prawdopodobieństwo wstrząsu: {seismic.get('probability_any_quake')}", f"poziom ryzyka: {seismic.get('risk_level')}"],
                    EPISTEMIC_PREDICTION,
                ))
        for migration in forecast.get("species_migrations", []):
            if float(migration.get("movement_likelihood", 0)) >= 0.4:
                claims.append(_claim(
                    f"{migration.get('species')} migruje w stronę regionu {migration.get('projected_region_pl')}.",
                    "species_migration",
                    {
                        "species": migration.get("species"),
                        "parameters": {"target_region": migration.get("projected_region")},
                    },
                    0.55,
                    [f"prawdopodobieństwo ruchu: {migration.get('movement_likelihood')}", f"trasa: {migration.get('migration_mode')}"],
                    EPISTEMIC_PREDICTION,
                ))
        return claims

    def from_retrospection(self, report):
        claims = []
        for hypothesis in (report or {}).get("causal_hypotheses", []):
            claims.append(_claim(
                hypothesis.get("text", ""),
                "qbrain_causal_hypothesis",
                {"parameters": {"basis": hypothesis.get("basis")}},
                float(hypothesis.get("confidence", 0.5)),
                [hypothesis.get("basis")],
                EPISTEMIC_HYPOTHESIS,
                source="Q-BRAIN retrospection (Pierścień A)",
            ))
        trends = ((report or {}).get("trends") or {}).get("strongest_trends", [])
        for trend in trends[:3]:
            claims.append(_claim(
                f"W regionie {trend.get('region_pl')} pole {trend.get('field')} {trend.get('direction')} ({trend.get('per_generation'):+.2f}/pokolenie).",
                "qbrain_region_trend",
                {"region": trend.get("region"), "parameters": {"field": trend.get("field")}},
                0.6,
                ["trend z kompletnych snapshotów osi czasu"],
                EPISTEMIC_HYPOTHESIS,
                source="Q-BRAIN retrospection (Pierścień A)",
            ))
        return claims

    def from_neural(self, network_summary):
        claims = []
        if not network_summary:
            return claims
        risk = network_summary.get("risk_activation")
        if risk is not None:
            claims.append(_claim(
                f"Sieć neuronów kuli ocenia bieżące ryzyko świata na {risk:.2f}.",
                "qbrain_neural_risk",
                {"parameters": {"risk_activation": risk}},
                0.55,
                [f"aktywacja jądra: {network_summary.get('core_activation')}", f"średnia aktywacja: {network_summary.get('mean_activation')}"],
                EPISTEMIC_HYPOTHESIS,
                source="Q-BRAIN neural network",
            ))
        strongest = network_summary.get("strongest_connections") or []
        if strongest:
            top = strongest[0]
            claims.append(_claim(
                f"Najsilniejsze połączenie sieci: {top.get('source')} -> {top.get('target')} (waga {top.get('weight')}).",
                "qbrain_neural_connection",
                {"parameters": {"source": top.get("source"), "target": top.get("target")}},
                0.6,
                ["wagi synaps kuli obliczeniowej"],
                EPISTEMIC_HYPOTHESIS,
                source="Q-BRAIN neural network",
            ))
        return claims

    def from_emergent(self, state=None):
        state = state or self.state
        claims = []
        emergent = state.get("emergent") if isinstance(state.get("emergent"), dict) else {}
        for chain in emergent.get("active_chains", []):
            if isinstance(chain, dict):
                claims.append(_claim(
                    f"Łańcuch emergentny {chain.get('id')} ({chain.get('rule_id')}) jest aktywny z intensywnością {chain.get('intensity')}.",
                    "emergent_chain",
                    {"parameters": {"chain_id": chain.get("id"), "rule_id": chain.get("rule_id")}},
                    0.65,
                    ["sygnały systemów świata podtrzymują łańcuch"],
                    EPISTEMIC_HYPOTHESIS,
                    source="Q-BRAIN emergent integration",
                ))
        return claims

    def from_input_signals(self, input_signals):
        """Hipotezy z wejścia informacyjnego: czyn gracza, pogoda, emergencja."""
        claims = []
        if not isinstance(input_signals, dict):
            return claims
        deed = input_signals.get("deed") or input_signals.get("player_deed")
        if isinstance(deed, dict) and deed.get("deed"):
            claims.append(_claim(
                f"Czyn {deed.get('deed')} gracza {deed.get('player', 'Marcus')} zmieni jego ścieżkę losu zgodnie z symulacją Q-BRAIN.",
                "player_morality",
                {"player": deed.get("player", "Marcus"),
                 "parameters": {"deed": deed.get("deed"), "region": deed.get("region")},
                 "input_refs": ["input:deed"], "premises": [f"czyn wejściowy: {deed.get('deed')}", f"region: {deed.get('region')}"]},
                0.55,
                ["sygnał wejściowy czynu gracza", "symulacja konsekwencji Pierścienia B"],
                EPISTEMIC_PREDICTION,
                source="Q-BRAIN input (WEJŚCIE INFORMACYJNE)",
            ))
        weather = input_signals.get("weather") or input_signals.get("weather_event")
        if weather:
            title = weather.get("title") if isinstance(weather, dict) else str(weather)
            claims.append(_claim(
                f"Sygnał pogodowy „{title}” wpłynie na ryzyko i emergencję świata w bieżącym pokoleniu.",
                "qbrain_weather_signal",
                {"parameters": {"weather": title}, "input_refs": ["input:weather"],
                 "premises": [f"pogoda wejściowa: {title}"]},
                0.5,
                ["sygnał wejściowy pogody", "prognoza pogody Q-BRAIN"],
                EPISTEMIC_PREDICTION,
                source="Q-BRAIN input (WEJŚCIE INFORMACYJNE)",
            ))
        emergent_event = input_signals.get("emergent_event") or input_signals.get("emergent")
        if isinstance(emergent_event, dict) and emergent_event.get("id"):
            claims.append(_claim(
                f"Łańcuch emergentny {emergent_event.get('id')} ({emergent_event.get('rule_id')}) jest aktywny z intensywnością {emergent_event.get('intensity')}.",
                "emergent_chain",
                {"parameters": {"chain_id": emergent_event.get("id"), "rule_id": emergent_event.get("rule_id")},
                 "input_refs": ["input:emergent_event"], "premises": ["zdarzenie emergentne z wejścia informacyjnego"]},
                0.6,
                ["sygnał wejściowy zdarzenia emergentnego", "sygnały systemów świata"],
                EPISTEMIC_HYPOTHESIS,
                source="Q-BRAIN input (WEJŚCIE INFORMACYJNE)",
            ))
        return claims

    def from_rings(self, rings, retrospection=None, projection=None):
        """Twierdzenia o pierścieniach: przyczyny błędów (A) i konsekwencje (B)."""
        claims = []
        if not isinstance(rings, dict):
            return claims
        ring_a = rings.get("ring_a") or {}
        ring_b = rings.get("ring_b") or {}
        claims.append(_claim(
            f"Pierścień A zawiera {len(ring_a.get('markers') or [])} markerów historii do analizy przyczyn błędów.",
            "qbrain_ring_a_history",
            {"parameters": {"markers": len(ring_a.get("markers") or [])},
             "ring_context": {"ring_a_markers": len(ring_a.get("markers") or []), "plane": ring_a.get("plane"), "direction": ring_a.get("direction")},
             "premises": ["markery Pierścienia A: snapshoty, decyzje, błędy, hipotezy przyczynowe"]},
            0.65,
            ["retrospekcja Pierścienia A", "oś czasu Q-BRAIN"],
            EPISTEMIC_HYPOTHESIS,
            source="Q-BRAIN rings (Pierścień A)",
        ))
        claims.append(_claim(
            f"Pierścień B zawiera {len(ring_b.get('markers') or [])} markerów scenariuszy do badania konsekwencji rozwiązań.",
            "qbrain_ring_b_scenarios",
            {"parameters": {"markers": len(ring_b.get("markers") or [])},
             "ring_context": {"ring_b_markers": len(ring_b.get("markers") or []), "plane": ring_b.get("plane"), "direction": ring_b.get("direction")},
             "premises": ["markery Pierścienia B: scenariusze, prawdopodobieństwa, prognozy"]},
            0.65,
            ["prospekcja Pierścienia B", "projekcja wariantów Q-BRAIN"],
            EPISTEMIC_PREDICTION,
            source="Q-BRAIN rings (Pierścień B)",
        ))
        return claims

    def from_entropy_backend(self, entropy=None, backend_comparison=None):
        claims = []
        if isinstance(entropy, dict):
            measurement = entropy.get("measurement") or entropy
            decision = entropy.get("decision") or {}
            claims.append(_claim(
                f"Entropia świata wynosi {measurement.get('observed_entropy')} i wymaga trybu {decision.get('mode', 'maintain_balance')}.",
                "qbrain_entropy_balance",
                {"parameters": {"observed_entropy": measurement.get("observed_entropy"), "mode": decision.get("mode")},
                 "premises": ["pomiar entropii naturalnej, poznawczej i emergentnej", "budżet sztucznej entropii NEON-a"]},
                0.6,
                ["moduł entropii Q-BRAIN", "sygnały emergencji i predykcji"],
                EPISTEMIC_HYPOTHESIS,
                source="Q-BRAIN entropy",
            ))
        if isinstance(backend_comparison, dict):
            claims.append(_claim(
                f"Backend hybrydowy H wybrał {backend_comparison.get('selected_variant')} dla operacji {backend_comparison.get('operation')} (przewaga Q: {backend_comparison.get('advantage_demonstrated')}).",
                "qbrain_backend_delegation",
                {"parameters": {"operation": backend_comparison.get("operation"), "advantage": backend_comparison.get("advantage_demonstrated")},
                 "premises": ["benchmark Q-BRAIN C vs kandydat Q", "próg przewagi jakości/czasu"]},
                0.65,
                ["porównanie backendów C/Q/H", "księga odpowiedzialności"],
                EPISTEMIC_HYPOTHESIS,
                source="Q-BRAIN backend H",
            ))
        return claims

    def normalize_extra_claims(self, extra_claims):
        """Zewnętrzne hipotezy (np. test błędnej hipotezy) jako twierdzenia cyklu."""
        claims = []
        for item in extra_claims or []:
            if isinstance(item, dict):
                claims.append(_claim(
                    item.get("text") or item.get("claim") or "",
                    item.get("kind", "qbrain_hypothesis"),
                    item.get("payload") or {"parameters": item.get("parameters") or {}, "region": item.get("region")},
                    item.get("confidence", 0.5),
                    item.get("evidence") or [],
                    item.get("epistemic_status", EPISTEMIC_HYPOTHESIS),
                    source=item.get("source", "Q-BRAIN hypothesis input"),
                ))
            elif isinstance(item, str):
                claims.append(_claim(item, "qbrain_hypothesis", {}, 0.5, [], EPISTEMIC_HYPOTHESIS,
                                     source="Q-BRAIN hypothesis input"))
        return claims

    def generate(self, projection=None, forecast=None, retrospection=None, network_summary=None,
                 input_signals=None, rings=None, entropy=None, backend_comparison=None, extra_claims=None):
        claims = []
        claims.extend(self.normalize_extra_claims(extra_claims))
        claims.extend(self.from_input_signals(input_signals))
        if projection:
            claims.extend(self.from_projection(projection))
        if forecast:
            claims.extend(self.from_forecast(forecast))
        if retrospection:
            claims.extend(self.from_retrospection(retrospection))
        if network_summary:
            claims.extend(self.from_neural(network_summary))
        claims.extend(self.from_rings(rings, retrospection=retrospection, projection=projection))
        claims.extend(self.from_entropy_backend(entropy=entropy, backend_comparison=backend_comparison))
        claims.extend(self.from_emergent())
        return claims

    def add_to_sci(self, claims):
        """Rejestruje twierdzenia zgodne z SCI; pozostałe zostają lokalne."""
        ensure_qbrain_state(self.state, contract=self.contract)
        try:
            import sci as _sci
        except Exception:
            return {"ok": False, "error": "SCI niedostępne", "registered": [], "local": claims}
        registered = []
        local = []
        for claim in claims:
            if claim.get("kind") not in SCI_SUPPORTED_KINDS:
                local.append(claim)
                continue
            payload = dict(claim.get("payload") or {})
            payload.update({
                "text": claim["text"],
                "kind": claim["kind"],
                "source": claim.get("source", "Q-BRAIN generator"),
                "confidence": claim.get("confidence", 0.5),
            })
            result = _sci.add_claim(self.state, payload, contract=self.contract, source_default="Q-BRAIN generator")
            if result.get("ok"):
                registered_claim = copy.deepcopy(claim)
                registered_claim["sci_claim_id"] = (result.get("claim") or {}).get("id")
                registered_claim["sci_duplicate"] = bool(result.get("duplicate"))
                registered.append(registered_claim)
            else:
                local.append(claim)
        return {"ok": True, "registered": registered, "local": local}


def generate_claims(state, projection=None, forecast=None, retrospection=None, network_summary=None,
                    contract=None, input_signals=None, rings=None, entropy=None,
                    backend_comparison=None, extra_claims=None):
    generator = ClaimGenerator(state, contract=contract)
    return generator.generate(
        projection=projection, forecast=forecast,
        retrospection=retrospection, network_summary=network_summary,
        input_signals=input_signals, rings=rings, entropy=entropy,
        backend_comparison=backend_comparison, extra_claims=extra_claims)


__all__ = ["ClaimGenerator", "generate_claims", "SCI_SUPPORTED_KINDS"]
