#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Pamięć długoterminowa Q-BRAIN 4D: trwała wiedza NEON-a o świecie.

Pamięć długoterminowa przechowuje wiedzę z etykietami epistemicznymi:
fakty zaobserwowane (bezpieczne regiony, cechy gatunków, reguły świata),
hipotezy przyczynowe z retrospekcji oraz lekcje z błędów SCI i księgi
odpowiedzialności. Fakty i hipotezy są zawsze rozdzielone — zapytanie
``facts_only`` zwraca wyłącznie wiedzę zaobserwowaną.
"""

from __future__ import annotations

import copy

from ..core.coordinate_system import (
    EPISTEMIC_HYPOTHESIS,
    EPISTEMIC_OBSERVED_FACT,
    merge_contract as _contract,
    now_iso as _now_iso,
    region_display as _region_display,
    round_value as _round,
)
from ..core.state_engine import ensure_qbrain_state

LONG_TERM_MAX = 600


def _store(state, contract=None):
    ensure_qbrain_state(state, contract=contract)
    return state["qbrain"]["memory"]["long_term"]


class LongTermMemory:
    """Trwała wiedza: klucz -> rekord z pewnością, dowodami i statusem."""

    def __init__(self, state, contract=None):
        self.state = state
        self.contract = _contract(contract)

    def learn(self, key, value, epistemic_status=EPISTEMIC_OBSERVED_FACT,
              confidence=0.8, evidence=None, source="Q-BRAIN"):
        store = _store(self.state, self.contract)
        generation = int(self.state.get("generation", 0))
        existing = store.get(key)
        record = {
            "key": key,
            "value": copy.deepcopy(value),
            "epistemic_status": epistemic_status,
            "confidence": _round(max(0.0, min(0.99, float(confidence)))),
            "evidence": copy.deepcopy(evidence or []),
            "source": source,
            "updated_generation": generation,
            "updated_at": _now_iso(),
            "reinforcements": int((existing or {}).get("reinforcements", 0)) + 1,
        }
        store[key] = record
        if len(store) > LONG_TERM_MAX:
            # Usuwaj najstarsze hipotezy najpierw; fakty chronimy dłużej.
            hypotheses = [k for k, v in store.items() if v.get("epistemic_status") != EPISTEMIC_OBSERVED_FACT]
            for old_key in hypotheses[: len(store) - LONG_TERM_MAX]:
                store.pop(old_key, None)
        return copy.deepcopy(record)

    def recall(self, key, default=None):
        record = _store(self.state, self.contract).get(key)
        return copy.deepcopy(record) if record else default

    def facts_only(self):
        return {
            key: copy.deepcopy(record)
            for key, record in _store(self.state, self.contract).items()
            if record.get("epistemic_status") == EPISTEMIC_OBSERVED_FACT
        }

    def hypotheses(self):
        return {
            key: copy.deepcopy(record)
            for key, record in _store(self.state, self.contract).items()
            if record.get("epistemic_status") == EPISTEMIC_HYPOTHESIS
        }

    def learn_from_world(self):
        """Uczy się trwałych faktów świata: bezpieczeństwo, gatunki, reguły."""
        learned = []
        always_safe = set(self.contract["always_seismic_safe"])
        for region in self.state.get("regions", []):
            name = region.get("region")
            seismic = int(region.get("seismic_activity", 0))
            learned.append(self.learn(
                f"region_safety:{name}",
                {
                    "region": name,
                    "region_pl": _region_display(name, self.contract),
                    "seismic_activity": seismic,
                    "always_safe": name in always_safe,
                    "safe_for_houses": seismic <= 0,
                },
                EPISTEMIC_OBSERVED_FACT,
                0.95 if name in always_safe else 0.85,
                evidence=[f"stan regionu {name}: seismic_activity={seismic}"],
                source="world_state",
            ))
        for species in self.state.get("species", []):
            learned.append(self.learn(
                f"species:{species.get('name')}",
                {
                    "species": species.get("name"),
                    "fitness": species.get("fitness"),
                    "traits": list(species.get("traits", [])),
                },
                EPISTEMIC_OBSERVED_FACT,
                0.9,
                evidence=[f"stan gatunku {species.get('name')} w pokoleniu {self.state.get('generation')}"],
                source="world_state",
            ))
        learned.append(self.learn(
            "world_rule:seismic_safety",
            "Bielsko-Biała i Wrocław są zawsze bezpieczne sejsmicznie; prognoza nie tworzy sejsmiki w regionach bezpiecznych.",
            EPISTEMIC_OBSERVED_FACT,
            0.99,
            evidence=["decyzja admina Marcusa", "kontrakt Q-BRAIN always_seismic_safe"],
            source="admin_decision",
        ))
        learned.append(self.learn(
            "world_rule:destruction_no_xp",
            "Za destrukcję nie ma XP; rozwój pochodzi z zadań, przetrwania i twórczości.",
            EPISTEMIC_OBSERVED_FACT,
            0.99,
            evidence=["decyzja admina Marcusa"],
            source="admin_decision",
        ))
        return learned

    def learn_from_retrospection(self, report):
        """Hipotezy przyczynowe retrospekcji trafiają do pamięci jako hipotezy."""
        learned = []
        for index, hypothesis in enumerate((report or {}).get("causal_hypotheses", [])):
            learned.append(self.learn(
                f"causal_hypothesis:{self.state.get('generation')}:{index}",
                hypothesis.get("text"),
                EPISTEMIC_HYPOTHESIS,
                float(hypothesis.get("confidence", 0.5)),
                evidence=[hypothesis.get("basis")],
                source="retrospection_ring_a",
            ))
        return learned

    def learn_from_errors(self):
        """Lekcje z błędów SCI i księgi odpowiedzialności jako trwała wiedza."""
        learned = []
        sci = self.state.get("sci") if isinstance(self.state.get("sci"), dict) else {}
        for error in sci.get("error_log", [])[-12:]:
            if isinstance(error, dict):
                learned.append(self.learn(
                    f"sci_lesson:{error.get('id')}",
                    error.get("lesson") or error.get("summary") or str(error)[:200],
                    EPISTEMIC_OBSERVED_FACT,
                    0.85,
                    evidence=[str(error.get("evidence") or "")[:200]],
                    source="SCI",
                ))
        responsibility = self.state.get("responsibility") if isinstance(self.state.get("responsibility"), dict) else {}
        for error in responsibility.get("errors", [])[-12:]:
            if isinstance(error, dict):
                learned.append(self.learn(
                    f"responsibility_lesson:{error.get('decision_id')}",
                    error.get("description"),
                    EPISTEMIC_OBSERVED_FACT,
                    0.85,
                    evidence=[f"klasa błędu: {error.get('class')}", f"poważność: {error.get('severity')}"],
                    source="Algorithmic Responsibility",
                ))
        return learned

    def summary(self):
        store = _store(self.state, self.contract)
        by_status = {}
        for record in store.values():
            by_status[record.get("epistemic_status")] = by_status.get(record.get("epistemic_status"), 0) + 1
        return {
            "count": len(store),
            "by_epistemic_status": by_status,
            "fact_count": by_status.get(EPISTEMIC_OBSERVED_FACT, 0),
            "hypothesis_count": by_status.get(EPISTEMIC_HYPOTHESIS, 0),
        }


def long_term_view(state, contract=None):
    memory = LongTermMemory(state, contract=contract)
    return {
        "ok": True,
        "summary": memory.summary(),
        "facts": memory.facts_only(),
        "hypotheses": memory.hypotheses(),
    }


__all__ = ["LongTermMemory", "long_term_view", "LONG_TERM_MAX"]
