#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Silnik rewizji Q-BRAIN 4D i dziennik epistemiczny NEON-a.

Rewizja zamyka cykl metapoznawczy: po krytyce i weryfikacji twierdzenie
zmienia pewność i status epistemiczny, a każda zmiana trafia do dziennika
epistemicznego (twierdzenia, dowody, niepewność, zmiany). Dziennik jest
zintegrowany z SCI (poprawki twierdzeń) i księgą Algorithmic Responsibility
(istotne rewizje rejestrowane jako decyzje z przesłankami). Rewizja nigdy
nie zamienia predykcji w fakt bez dowodów obserwacyjnych.
"""

from __future__ import annotations

import copy

from ..core.coordinate_system import (
    EPISTEMIC_COUNTERFACTUAL,
    EPISTEMIC_HYPOTHESIS,
    EPISTEMIC_JOURNAL_MAX_ENTRIES,
    EPISTEMIC_OBSERVED_FACT,
    EPISTEMIC_PREDICTION,
    clamp_value as _clamp,
    merge_contract as _contract,
    now_iso as _now_iso,
    round_value as _round,
)
from ..core.state_engine import ensure_qbrain_state
from .critic import ClaimCritic
from .generator import ClaimGenerator
from .verifier import VERDICT_INCONCLUSIVE, VERDICT_PARTIALLY, VERDICT_REFUTED, VERDICT_SUPPORTED, ClaimVerifier


class EpistemicJournal:
    """Dziennik epistemiczny: twierdzenia, dowody, niepewność i zmiany."""

    def __init__(self, state, contract=None):
        self.state = state
        self.contract = _contract(contract)

    def _store(self):
        ensure_qbrain_state(self.state, contract=self.contract)
        return self.state["qbrain"]["epistemic_journal"]

    def record(self, claim, critique=None, verification=None, revision=None):
        store = self._store()
        entry = {
            "id": f"EPI-{len(store) + 1:05d}",
            "timestamp": _now_iso(),
            "generation": int(self.state.get("generation", 0)),
            "claim_text": claim.get("text"),
            "claim_kind": claim.get("kind"),
            "sci_claim_id": claim.get("sci_claim_id"),
            "epistemic_status_before": claim.get("epistemic_status"),
            "confidence_before": claim.get("confidence"),
            "critiques": copy.deepcopy((critique or {}).get("local_critiques", [])),
            "max_critique_severity": (critique or {}).get("max_severity"),
            "verdict": (verification or {}).get("verdict"),
            "evidence": copy.deepcopy((verification or {}).get("evidence", [])),
            "uncertainty": _round(1.0 - float((verification or {}).get("confidence", claim.get("confidence", 0.5)))),
            "revision": copy.deepcopy(revision or {}),
            "self_criticism_sentence": (verification or {}).get("self_criticism_sentence"),
        }
        store.append(entry)
        del store[:-EPISTEMIC_JOURNAL_MAX_ENTRIES]
        return copy.deepcopy(entry)

    def entries(self, limit=80, kind=None):
        store = self._store()
        items = [e for e in store if not kind or e.get("claim_kind") == kind]
        return copy.deepcopy(items[-int(limit):])

    def summary(self):
        store = self._store()
        by_verdict = {}
        for entry in store:
            by_verdict[entry.get("verdict")] = by_verdict.get(entry.get("verdict"), 0) + 1
        return {
            "count": len(store),
            "by_verdict": by_verdict,
            "latest": copy.deepcopy(store[-1]) if store else None,
        }


class RevisionEngine:
    """Silnik rewizji: aktualizuje twierdzenia po weryfikacji i zapisuje zmiany."""

    def __init__(self, state, contract=None):
        self.state = state
        self.contract = _contract(contract)
        self.journal = EpistemicJournal(state, contract=contract)

    def revise(self, claim, critique=None, verification=None, register_responsibility=False):
        verdict = (verification or {}).get("verdict", VERDICT_INCONCLUSIVE)
        confidence_after = float((verification or {}).get("confidence", claim.get("confidence", 0.5)))
        status_before = claim.get("epistemic_status", EPISTEMIC_HYPOTHESIS)
        status_after = (verification or {}).get("epistemic_status_after", status_before)
        revised_text = claim.get("text")
        change = "bez zmiany statusu"
        if verdict == VERDICT_REFUTED:
            status_after = EPISTEMIC_HYPOTHESIS
            revised_text = f"[odrzucone] {claim.get('text')}"
            change = "twierdzenie odrzucone po weryfikacji; pewność obniżona, status cofnięty do hipotezy"
        elif verdict == VERDICT_SUPPORTED:
            if status_before == EPISTEMIC_PREDICTION:
                status_after = EPISTEMIC_PREDICTION
                change = "predykcja wsparta dowodami modelu; pozostaje predykcją, nie faktem"
            elif status_after == EPISTEMIC_OBSERVED_FACT:
                change = "twierdzenie potwierdzone dowodami obserwacyjnymi; status: fakt zaobserwowany"
            else:
                change = "twierdzenie wsparte dowodami; pewność zaktualizowana"
        elif verdict == VERDICT_PARTIALLY:
            change = "twierdzenie częściowo wsparte; zakres zawężony do dowodów"
        else:
            change = "brak rozstrzygnięcia; twierdzenie pozostaje hipotezą z jawnie oznaczoną niepewnością"
        revision = {
            "verdict": verdict,
            "confidence_before": claim.get("confidence"),
            "confidence_after": _round(_clamp(confidence_after, 0.05, 0.95)),
            "epistemic_status_before": status_before,
            "epistemic_status_after": status_after,
            "revised_text": revised_text,
            "change": change,
            "usable_for_decision": verdict in (VERDICT_SUPPORTED, VERDICT_PARTIALLY),
            "decision_use_note": (
                "Decyzje NEON-a mogą opierać się na twierdzeniach zweryfikowanych "
                "albo jawnie oznaczonych jako hipotezy (polityka SCI)."
            ),
        }
        journal_entry = self.journal.record(claim, critique=critique, verification=verification, revision=revision)
        responsibility_decision = None
        if register_responsibility and verdict == VERDICT_REFUTED:
            responsibility_decision = self._register_revision_decision(claim, verification, revision)
        return {
            "claim": copy.deepcopy(claim),
            "revision": revision,
            "journal_entry": journal_entry,
            "responsibility_decision": responsibility_decision,
        }

    def _register_revision_decision(self, claim, verification, revision):
        try:
            import responsibility as _responsibility
        except Exception:
            return None
        entry = _responsibility.register_decision(
            self.state,
            "algorithm_correction",
            f"Rewizja twierdzenia Q-BRAIN: {str(claim.get('text'))[:80]}",
            description=revision.get("change", ""),
            source="neon_autonomous",
            actor="NEON",
            premises={
                "qbrain_claim": claim.get("text"),
                "claim_kind": claim.get("kind"),
                "sci_claim_id": claim.get("sci_claim_id"),
                "verdict": (verification or {}).get("verdict"),
                "evidence": copy.deepcopy((verification or {}).get("evidence", [])),
            },
            expected_effects=[],
            horizon_generations=1,
        )
        return entry

    def revise_all(self, claims, critiques, verifications, register_responsibility=False):
        results = []
        for claim, critique, verification in zip(claims, critiques, verifications):
            results.append(self.revise(
                claim, critique=critique, verification=verification,
                register_responsibility=register_responsibility))
        return results


def run_metacognition_cycle(state, projection=None, forecast=None, retrospection=None,
                            network_summary=None, contract=None, register_responsibility=False):
    """Pełny cykl metapoznawczy: generator -> krytyk -> weryfikator -> rewizja.

    Cykl zapisuje dziennik epistemiczny w stanie Q-BRAIN. Twierdzenia SCI
    przechodzą krytykę i weryfikację SCI; istotne rewizje (odrzucenia) mogą
    zostać zarejestrowane w księdze odpowiedzialności.
    """
    ensure_qbrain_state(state, contract=contract)
    generator = ClaimGenerator(state, contract=contract)
    claims = generator.generate(
        projection=projection, forecast=forecast,
        retrospection=retrospection, network_summary=network_summary)
    registration = generator.add_to_sci(claims)
    all_claims = registration.get("registered", []) + registration.get("local", [])
    critic = ClaimCritic(state, contract=contract)
    critiques = critic.critique_all(all_claims)
    verifier = ClaimVerifier(state, contract=contract)
    verifications = verifier.verify_all(all_claims, projection=projection, retrospection=retrospection)
    revision_engine = RevisionEngine(state, contract=contract)
    revisions = revision_engine.revise_all(
        all_claims, critiques, verifications,
        register_responsibility=register_responsibility)
    verdict_counts = {}
    for verification in verifications:
        verdict_counts[verification.get("verdict")] = verdict_counts.get(verification.get("verdict"), 0) + 1
    self_criticism = next(
        (v.get("self_criticism_sentence") for v in verifications if v.get("self_criticism_sentence")),
        "Samokrytyka: NEON oznacza niepewność twierdzeń, zamiast ukrywać ją za pewnością modelu.",
    )
    report = {
        "ok": True,
        "cycle": ["generowanie twierdzeń", "krytykowanie twierdzeń", "weryfikacja dowodów", "rewizja i dziennik epistemiczny"],
        "claims_generated": len(all_claims),
        "claims_registered_in_sci": len(registration.get("registered", [])),
        "claims_local": len(registration.get("local", [])),
        "verdict_counts": verdict_counts,
        "claims": all_claims,
        "critiques": critiques,
        "verifications": verifications,
        "revisions": revisions,
        "epistemic_journal": revision_engine.journal.summary(),
        "self_criticism_sentence": self_criticism,
        "epistemic_policy": (
            "Fakty zaobserwowane, predykcje, hipotezy, symulacje i kontrfaktyki "
            "są rozdzielone we wszystkich warstwach pamięci i metapoznania."
        ),
    }
    state["qbrain"]["last_metacognition"] = {
        "timestamp": _now_iso(),
        "generation": int(state.get("generation", 0)),
        "claims_generated": report["claims_generated"],
        "verdict_counts": verdict_counts,
        "self_criticism_sentence": self_criticism,
    }
    return report


def epistemic_journal_view(state, limit=80, contract=None):
    journal = EpistemicJournal(state, contract=contract)
    return {"ok": True, "summary": journal.summary(), "entries": journal.entries(limit=limit)}


__all__ = [
    "EpistemicJournal", "RevisionEngine", "run_metacognition_cycle",
    "epistemic_journal_view",
]
