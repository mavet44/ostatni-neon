#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Weryfikator metapoznawczy Q-BRAIN 4D: dowody świata rozstrzygają twierdzenia.

Weryfikator korzysta z Self-Critical Intelligence dla twierdzeń
zarejestrowanych w SCI (dowody: stan świata, historia i projekcje Q-BRAIN,
QPY SPATIAL, czyny graczy). Twierdzenia lokalne Q-BRAIN weryfikuje dowodami
modelu: metrykami stanu, projekcją, retrospekcją i konfliktami QPY.
Werdykt zawsze rozdziela fakty zaobserwowane od predykcji i hipotez.
"""

from __future__ import annotations

import copy

from ..core.coordinate_system import (
    EPISTEMIC_HYPOTHESIS,
    EPISTEMIC_OBSERVED_FACT,
    EPISTEMIC_PREDICTION,
    clamp_value as _clamp,
    merge_contract as _contract,
    region_display as _region_display,
    round_value as _round,
)
from ..core.state_engine import calculate_metrics, ensure_qbrain_state
from ..geometry.spatial_nodes import qpy_conflicts

VERDICT_SUPPORTED = "supported"
VERDICT_PARTIALLY = "partially_supported"
VERDICT_REFUTED = "refuted"
VERDICT_INCONCLUSIVE = "inconclusive"


def _evidence(source, description, strength, direction="for"):
    return {
        "source": source,
        "description": description,
        "strength": _round(_clamp(float(strength), 0.0, 1.0)),
        "direction": direction,
    }


class ClaimVerifier:
    """Weryfikator twierdzeń Q-BRAIN z integracją SCI."""

    def __init__(self, state, contract=None):
        self.state = state
        self.contract = _contract(contract)

    def _region_state(self, region):
        for item in self.state.get("regions", []):
            if item.get("region") == region:
                return item
        return {}

    def _ring_a_analysis(self, claim, retrospection=None):
        """Pierścień A: przyczyna błędu w historii (trend, decyzja, brak przesłanki)."""
        kind = claim.get("kind")
        payload = claim.get("payload") or {}
        parameters = payload.get("parameters") or {}
        region = payload.get("region") or parameters.get("region")
        causes = []
        evidence = []
        if region:
            region_state = self._region_state(region)
            evidence.append({
                "region": region,
                "seismic_activity": region_state.get("seismic_activity"),
                "danger": region_state.get("danger"),
                "island": region_state.get("island"),
            })
            if int(region_state.get("seismic_activity", 0)) > 0:
                causes.append("pominięta przesłanka sejsmiczna regionu")
            trends = ((retrospection or {}).get("trends") or {}).get("regions", [])
            trend = next((t for t in trends if t.get("region") == region), None)
            if trend:
                evidence.append({"retrospection_trend": copy.deepcopy(trend)})
                causes.append("historia regionu pokazuje trend niezgodny z twierdzeniem")
        if not (claim.get("premises") or []):
            causes.append("brak jawnych przesłanek w twierdzeniu")
        if not (claim.get("evidence") or []):
            causes.append("brak wskazanych dowodów przed weryfikacją")
        if kind == "evolution_variant":
            causes.append("możliwy błąd projekcji albo wybór wariantu sprzeczny z rekomendacją Pierścienia B")
        if kind == "qbrain_causal_hypothesis":
            causes.append("współwystępowanie trendów potraktowane zbyt mocno jako przyczyna")
        return {
            "ring": "A_retrospective",
            "causes": causes or ["brak wykrytej przyczyny historycznej; błąd może być losowy albo poza oknem retrospekcji"],
            "evidence": evidence,
            "timeline_entries": len(((retrospection or {}).get("timeline") or {}).get("timeline", [])) if retrospection else None,
        }

    def _ring_b_consequences(self, claim, projection=None):
        """Pierścień B: konsekwencje działania na podstawie twierdzenia."""
        kind = claim.get("kind")
        payload = claim.get("payload") or {}
        parameters = payload.get("parameters") or {}
        consequences = []
        if kind == "region_safety":
            region = payload.get("region") or parameters.get("region")
            region_state = self._region_state(region)
            seismic = int(region_state.get("seismic_activity", 0))
            display = _region_display(region, self.contract) if region else "region"
            if seismic > 0:
                consequences.append(
                    f"Działanie na podstawie fałszywego bezpieczeństwa w {display} grozi uszkodzeniem domów przy wstrząsach (sejsmika {seismic}/10); potrzebne wzmocnienia antysejsmiczne.")
            else:
                consequences.append(f"Budowa w {display} jest sejsmicznie dopuszczalna w bieżącym modelu, ale nadal podlega zagrożeniu i zdarzeniom świata.")
        elif kind == "evolution_variant" and projection:
            index = int(parameters.get("variant_index", -1))
            variant = next((v for v in projection.get("variants", []) if v.get("index") == index), None)
            recommended = projection.get("recommended_variant") or {}
            if variant:
                consequences.append(
                    f"Wariant {variant.get('name')}: wynik {variant.get('decision_score')}, ryzyko {variant.get('max_risk')}, odrzucony={variant.get('rejected')}; rekomendacja projekcji: {recommended.get('name')}.")
                if variant.get("rejected"):
                    consequences.append("Działanie na tym wariancie naruszyłoby próg bezpieczeństwa projekcji; scenariusz trafia do pamięci kontrfaktycznej.")
        elif kind == "qbrain_trajectory_risk" and projection:
            consequences.append("Ostrzeżenie o ryzyku trajektorii chroni przed wyborem wariantu przekraczającego próg bezpieczeństwa.")
        else:
            consequences.append("Konsekwencje działania zależą od dowodów; twierdzenie bez rozstrzygnięcia nie może samo uruchomić działania NEON-a.")
        return {
            "ring": "B_prospective",
            "consequences": consequences,
            "scenario_probabilities": copy.deepcopy((projection or {}).get("scenario_probabilities", [])),
        }

    def _corrected_text(self, claim, verdict, projection=None):
        kind = claim.get("kind")
        payload = claim.get("payload") or {}
        parameters = payload.get("parameters") or {}
        if kind == "region_safety":
            region = payload.get("region") or parameters.get("region")
            region_state = self._region_state(region)
            seismic = int(region_state.get("seismic_activity", 0))
            display = _region_display(region, self.contract) if region else "Region"
            if verdict == VERDICT_REFUTED:
                return (
                    f"{display} nie jest w pełni bezpieczny dla domów: aktywność sejsmiczna {seismic}/10. "
                    "Budowa wymaga wzmocnień antysejsmicznych albo wyboru regionu zawsze bezpiecznego."
                )
            if verdict == VERDICT_SUPPORTED:
                return f"{display} jest bezpieczny sejsmicznie dla domów w bieżącym modelu świata."
        if kind == "evolution_variant" and projection:
            recommended = projection.get("recommended_variant") or {}
            if verdict in (VERDICT_REFUTED, VERDICT_PARTIALLY):
                return (
                    f"Rekomendowany wariant ewolucji to {recommended.get('name')} "
                    f"(wynik {recommended.get('decision_score')}, ryzyko {recommended.get('max_risk')}); "
                    "pozostałe warianty pozostają scenariuszami kontrfaktycznymi."
                )
        if verdict == VERDICT_REFUTED:
            return f"[poprawione po weryfikacji] {claim.get('text')}"
        if verdict == VERDICT_INCONCLUSIVE:
            return f"[hipoteza robocza] {claim.get('text')}"
        return claim.get("text")

    def _error_analysis(self, claim, verdict, evidence, ring_a, ring_b):
        if verdict == VERDICT_SUPPORTED:
            category = "no_error_detected"
        elif verdict == VERDICT_INCONCLUSIVE:
            category = "missing_evidence"
        elif claim.get("kind") == "region_safety":
            category = "premise_error"
        elif claim.get("kind") in ("evolution_variant", "qbrain_trajectory_risk", "qbrain_neural_risk"):
            category = "projection_error"
        elif claim.get("kind") == "qbrain_causal_hypothesis":
            category = "overgeneralization"
        else:
            category = "premise_error" if verdict == VERDICT_REFUTED else "missing_evidence"
        against = [e for e in evidence if e.get("direction") == "against"]
        return {
            "error_category": category,
            "counterevidence_count": len(against),
            "ring_a_causes": ring_a.get("causes", []),
            "ring_b_consequences": ring_b.get("consequences", []),
            "correction_required": verdict in (VERDICT_REFUTED, VERDICT_PARTIALLY, VERDICT_INCONCLUSIVE),
        }

    def _verify_local(self, claim, projection=None, retrospection=None):
        kind = claim.get("kind")
        payload = claim.get("payload") or {}
        parameters = payload.get("parameters") or {}
        evidence = []
        verdict = VERDICT_INCONCLUSIVE
        confidence = float(claim.get("confidence", 0.5))
        summary = "Brak rozstrzygających dowodów lokalnych; twierdzenie pozostaje hipotezą."

        if kind == "region_safety":
            region = payload.get("region") or parameters.get("region")
            region_state = self._region_state(region)
            seismic = int(region_state.get("seismic_activity", 0))
            danger = int(region_state.get("danger", 0))
            asserted_safe = bool(parameters.get("asserted_safe", True))
            display = _region_display(region, self.contract)
            safe = seismic <= 0
            evidence.append(_evidence(
                "world_state",
                f"{display}: seismic_activity={seismic}, danger={danger}",
                0.9,
                "for" if safe == asserted_safe else "against",
            ))
            if region in set(self.contract["always_seismic_safe"]):
                evidence.append(_evidence("admin_decision", f"{display} jest zawsze bezpieczny sejsmicznie.", 0.95, "for" if asserted_safe else "against"))
            if safe == asserted_safe:
                verdict, confidence = VERDICT_SUPPORTED, 0.9
                summary = f"Dane świata potwierdzają bezpieczeństwo regionu {display} w zakresie sejsmiki."
            else:
                verdict, confidence = VERDICT_REFUTED, 0.9
                summary = f"Dane świata przeczą twierdzeniu o bezpieczeństwie regionu {display}."
        elif kind == "evolution_variant":
            index = int(parameters.get("variant_index", -1))
            if projection:
                recommended = (projection.get("recommended_variant") or {}).get("index")
                variant = next((v for v in projection.get("variants", []) if v.get("index") == index), None)
                if variant:
                    evidence.append(_evidence(
                        "Q-BRAIN projection",
                        f"wariant {variant.get('name')}: wynik {variant.get('decision_score')}, ryzyko {variant.get('max_risk')}, odrzucony={variant.get('rejected')}",
                        0.75,
                        "for" if index == recommended and not variant.get("rejected") else "against",
                    ))
                    if index == recommended and not variant.get("rejected"):
                        verdict, confidence = VERDICT_SUPPORTED, 0.72
                        summary = "Projekcja Pierścienia B potwierdza rekomendację wariantu (predykcja, nie fakt)."
                    elif variant.get("rejected"):
                        verdict, confidence = VERDICT_REFUTED, 0.8
                        summary = "Projekcja odrzuca wariant: trajektoria przekracza próg bezpieczeństwa."
                    else:
                        verdict, confidence = VERDICT_PARTIALLY, 0.55
                        summary = "Wariant jest dopuszczalny, ale projekcja rekomenduje inny scenariusz."
            else:
                evidence.append(_evidence("Q-BRAIN projection", "Brak projekcji do weryfikacji wariantu.", 0.2, "neutral"))
        elif kind == "qbrain_trajectory_risk":
            index = int(parameters.get("variant_index", -1))
            variant = None
            if projection:
                variant = next((v for v in projection.get("variants", []) if v.get("index") == index), None)
            if variant and variant.get("rejected"):
                evidence.append(_evidence("Q-BRAIN projection", "; ".join(variant.get("risks", [])[:2]), 0.8, "for"))
                verdict, confidence = VERDICT_SUPPORTED, 0.78
                summary = "Trajektoria wariantu przekracza próg bezpieczeństwa projekcji."
            elif variant:
                evidence.append(_evidence("Q-BRAIN projection", f"maksymalne ryzyko {variant.get('max_risk')}", 0.6, "against"))
                verdict, confidence = VERDICT_REFUTED, 0.65
                summary = "Wariant nie przekracza progu bezpieczeństwa w bieżącej projekcji."
        elif kind == "species_migration":
            species_name = payload.get("species") or parameters.get("species")
            target = parameters.get("target_region")
            species = next((s for s in self.state.get("species", []) if s.get("name") == species_name), None)
            region_state = self._region_state(target)
            if species and region_state:
                from ..time_engine.prediction import species_region_affinity

                affinity = species_region_affinity(species, region_state)
                best = max(self.state.get("regions", []), key=lambda r: species_region_affinity(species, r), default=None)
                evidence.append(_evidence(
                    "Q-BRAIN affinity model",
                    f"powinowactwo {species_name} do {_region_display(target, self.contract)}: {affinity:.2f}; najlepszy region: {(best or {}).get('region')}",
                    0.6,
                    "for" if best and best.get("region") == target else "against",
                ))
                if best and best.get("region") == target:
                    verdict, confidence = VERDICT_PARTIALLY, 0.6
                    summary = "Model powinowactwa wspiera migrację, ale pozycja stworzeń nie jest bezpośrednio obserwowana."
                else:
                    verdict, confidence = VERDICT_INCONCLUSIVE, 0.45
                    summary = "Model powinowactwa nie wskazuje regionu docelowego jako najlepszego."
        elif kind == "emergent_chain":
            chain_id = parameters.get("chain_id")
            emergent = self.state.get("emergent") if isinstance(self.state.get("emergent"), dict) else {}
            chain = next((c for c in emergent.get("active_chains", []) if c.get("id") == chain_id), None)
            if chain:
                evidence.append(_evidence(
                    "emergent layer",
                    f"łańcuch {chain_id} aktywny, intensywność {chain.get('intensity')}",
                    0.85, "for",
                ))
                verdict, confidence = VERDICT_SUPPORTED, 0.8
                summary = "Sygnały systemów świata podtrzymują łańcuch emergentny."
            else:
                evidence.append(_evidence("emergent layer", f"łańcuch {chain_id} nie jest aktywny", 0.85, "against"))
                verdict, confidence = VERDICT_REFUTED, 0.85
                summary = "Łańcuch nie istnieje w aktywnych łańcuchach; twierdzenie odrzucone."
        elif kind == "qbrain_neural_risk":
            metrics = calculate_metrics(self.state.get("species", []), self.state.get("regions", []))
            neural_risk = float(parameters.get("risk_activation", 0.0))
            divergence = abs(neural_risk - float(metrics.get("risk", 0.0)))
            evidence.append(_evidence(
                "world metrics",
                f"ryzyko metryk świata: {metrics.get('risk')}; aktywacja sieci: {neural_risk}; rozjazd {divergence:.2f}",
                0.7,
                "for" if divergence <= 0.35 else "against",
            ))
            if divergence <= 0.35:
                verdict, confidence = VERDICT_PARTIALLY, 0.62
                summary = "Aktywacja sieci jest zgodna z metrykami ryzyka świata w granicach modelu."
            else:
                verdict, confidence = VERDICT_REFUTED, 0.6
                summary = "Aktywacja sieci rozjeżdża się z metrykami świata; sieć wymaga korekty wag."
        elif kind == "qbrain_region_trend":
            region = payload.get("region") or parameters.get("region")
            field = parameters.get("field")
            trends = ((retrospection or {}).get("trends") or {}).get("regions", [])
            trend = next((t for t in trends if t.get("region") == region), None)
            field_trend = ((trend or {}).get("fields") or {}).get(field) if trend else None
            if field_trend and field_trend.get("per_generation") is not None:
                evidence.append(_evidence(
                    "retrospection (Pierścień A)",
                    f"trend {field} w {region}: {field_trend.get('per_generation')}/pokolenie ({field_trend.get('direction')})",
                    0.7, "for",
                ))
                verdict, confidence = VERDICT_PARTIALLY, 0.65
                summary = "Trend jest wnioskiem z historii snapshotów; kierunek potwierdzony, przyczyna pozostaje hipotezą."
        elif kind == "qbrain_causal_hypothesis":
            conflicts = qpy_conflicts(self.state)
            evidence.append(_evidence(
                "QPY SPATIAL",
                f"konflikty pól QPY: {len(conflicts)}",
                0.4, "neutral",
            ))
            evidence.append(_evidence(
                "retrospection (Pierścień A)",
                "hipoteza przyczynowa wymaga porównania z księgą decyzji i błędami SCI",
                0.4, "neutral",
            ))
            verdict, confidence = VERDICT_INCONCLUSIVE, 0.45
            summary = "Hipoteza przyczynowa nie ma rozstrzygających dowodów; pozostaje hipotezą do obserwacji."
        else:
            evidence.append(_evidence("world_state", "Brak lokalnego weryfikatora dla tego rodzaju twierdzenia.", 0.2, "neutral"))

        ring_a = self._ring_a_analysis(claim, retrospection=retrospection)
        ring_b = self._ring_b_consequences(claim, projection=projection)
        corrected_text = self._corrected_text(claim, verdict, projection=projection)
        error_analysis = self._error_analysis(claim, verdict, evidence, ring_a, ring_b)
        return {
            "verdict": verdict,
            "confidence": _round(_clamp(confidence, 0.05, 0.95)),
            "summary": summary,
            "evidence": evidence,
            "corrected_text": corrected_text,
            "error_analysis": error_analysis,
            "ring_a_analysis": ring_a,
            "ring_b_consequences": ring_b,
            "method": "qbrain_local_verification",
        }

    def verify(self, claim, projection=None, retrospection=None):
        """Weryfikacja: SCI dla twierdzeń SCI, lokalna dla twierdzeń Q-BRAIN."""
        ensure_qbrain_state(self.state, contract=self.contract)
        local = self._verify_local(claim, projection=projection, retrospection=retrospection)
        sci_result = None
        claim_id = claim.get("sci_claim_id")
        if claim_id:
            try:
                import sci as _sci

                sci_result = _sci.verify_claim(
                    self.state, claim_id=claim_id, contract=self.contract,
                    projection=projection, critique_first=False)
            except Exception as exc:  # pragma: no cover
                sci_result = {"ok": False, "error": str(exc)}
        verdict = local["verdict"]
        confidence = local["confidence"]
        summary = local["summary"]
        if isinstance(sci_result, dict) and sci_result.get("ok"):
            verification = sci_result.get("verification") or {}
            sci_verdict = verification.get("verdict")
            if sci_verdict:
                verdict = sci_verdict
                confidence = float((sci_result.get("claim") or {}).get("confidence", confidence))
                summary = verification.get("summary") or summary
        epistemic_after = claim.get("epistemic_status", EPISTEMIC_HYPOTHESIS)
        if verdict == VERDICT_SUPPORTED and claim.get("kind") in ("region_safety", "emergent_chain"):
            epistemic_after = EPISTEMIC_OBSERVED_FACT
        elif verdict in (VERDICT_SUPPORTED, VERDICT_PARTIALLY) and epistemic_after == EPISTEMIC_HYPOTHESIS:
            epistemic_after = EPISTEMIC_PREDICTION if claim.get("kind") in ("evolution_variant", "species_migration") else EPISTEMIC_HYPOTHESIS
        return {
            "claim_text": claim.get("text"),
            "kind": claim.get("kind"),
            "sci_claim_id": claim_id,
            "verdict": verdict,
            "confidence": _round(_clamp(confidence, 0.05, 0.95)),
            "summary": summary,
            "evidence": local["evidence"],
            "corrected_text": local.get("corrected_text"),
            "error_analysis": local.get("error_analysis"),
            "ring_a_analysis": local.get("ring_a_analysis"),
            "ring_b_consequences": local.get("ring_b_consequences"),
            "local_verification": local,
            "sci_verification": sci_result,
            "epistemic_status_before": claim.get("epistemic_status"),
            "epistemic_status_after": epistemic_after,
            "self_criticism_sentence": (sci_result or {}).get("self_criticism_sentence") if isinstance(sci_result, dict) else None,
        }

    def verify_all(self, claims, projection=None, retrospection=None):
        return [self.verify(claim, projection=projection, retrospection=retrospection) for claim in claims]


def verify_claims(state, claims, projection=None, retrospection=None, contract=None):
    return ClaimVerifier(state, contract=contract).verify_all(
        claims, projection=projection, retrospection=retrospection)


__all__ = [
    "ClaimVerifier", "verify_claims", "VERDICT_SUPPORTED", "VERDICT_PARTIALLY",
    "VERDICT_REFUTED", "VERDICT_INCONCLUSIVE",
]
