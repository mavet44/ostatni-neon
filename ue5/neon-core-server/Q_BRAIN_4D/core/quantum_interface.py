#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Interfejs backendów Q-BRAIN: warianty C (klasyczny), Q (kwantowy), H (hybrydowy).

Decyzje Wiktora (2026-12-13):

- **Q-BRAIN C — klasyczny.** Wykorzystuje CPU, GPU (opcjonalnie), pamięć RAM
  i klasyczne algorytmy. To najlepszy punkt rozpoczęcia projektu i bieżąca
  implementacja pakietu Q_BRAIN_4D v1.0 (`ClassicalBackend`).
- **Q-BRAIN Q — kwantowy.** Wariant badawczy wykorzystujący rzeczywiste
  układy kwantowe do określonych operacji (np. optymalizacja wag połączeń,
  przeszukiwanie scenariuszy). Wymaga odpowiedniego sprzętu i algorytmów
  kwantowych. Projekt nie posiada komputera kwantowego, więc
  `QuantumBackendStub` jawnie zgłasza niedostępność — bez udawania
  obliczeń kwantowych.
- **Q-BRAIN H — hybrydowy.** Klasyczny system zarządza pamięcią,
  przestrzenią i logiką, a procesor kwantowy może wykonywać wybrane
  zadania, jeśli rzeczywiście zapewnia przewagę. `HybridBackend`
  deleguje operację do kandydata kwantowego wyłącznie po teście przewagi
  (jakość i czas względem linii bazowej C); decyzje o delegowaniu trafiają
  do księgi odpowiedzialności z przesłankami benchmarku.

Zasada fundamentalna obowiązuje także tutaj: inteligencja (i przewaga
backendu) jest oceniana mierzalnymi wynikami, nie deklaracjami.
"""

from __future__ import annotations

import copy
import math
import os
import platform
import shutil
import time
from abc import ABC, abstractmethod
from dataclasses import dataclass, field

from .coordinate_system import (
    IMPLEMENTED_VARIANT,
    QUANTUM_STATUS,
    VARIANT_C,
    VARIANT_H,
    VARIANT_PLAN,
    VARIANT_Q,
    clamp_value as _clamp,
    round_value as _round,
)

QUANTUM_OPERATIONS = ("optimize_weights", "search_scenarios")
OPERATION_DESCRIPTIONS_PL = {
    "optimize_weights": "optymalizacja wag połączeń sieci neuronów kuli",
    "search_scenarios": "przeszukiwanie scenariuszy Pierścienia B (warianty ewolucji)",
}
# Próg przewagi hybrydowej: kandydat kwantowy musi być mierzalnie lepszy,
# nie tylko „inny”. Jakość: poprawa względna >= 5% albo czas >= 1,25x przy
# jakości nie gorszej niż tolerancja 1%.
HYBRID_QUALITY_ADVANTAGE = 0.05
HYBRID_TIME_ADVANTAGE = 1.25
HYBRID_QUALITY_TOLERANCE = 0.01


class QuantumHardwareUnavailable(RuntimeError):
    """Brak rzeczywistego sprzętu kwantowego dla wariantu Q-BRAIN Q."""


def _ram_total_mb():
    try:
        with open("/proc/meminfo", "r", encoding="utf-8") as handle:
            for line in handle:
                if line.startswith("MemTotal:"):
                    parts = line.split()
                    return int(int(parts[1]) / 1024)
    except Exception:
        return None
    return None


def _gpu_info():
    """Wykrywanie GPU bez wymogu: środowisko, narzędzia, urządzenia, biblioteki."""
    env_visible = os.environ.get("CUDA_VISIBLE_DEVICES")
    nvidia_smi = shutil.which("nvidia-smi")
    devices = []
    try:
        devices = sorted(p for p in os.listdir("/dev") if p.startswith("nvidia"))
    except Exception:
        devices = []
    libraries = []
    for name in ("torch", "cupy", "tensorflow"):
        try:
            __import__(name)
            libraries.append(name)
        except Exception:
            pass
    available = bool(devices or nvidia_smi or (env_visible not in (None, "", "-1")))
    return {
        "available": available,
        "required": False,
        "cuda_visible_devices": env_visible,
        "nvidia_smi": nvidia_smi,
        "devices": devices,
        "libraries_detected": libraries,
        "note": "GPU jest opcjonalnym przyspieszeniem Q-BRAIN C; brak GPU nie blokuje projektu",
    }


def detect_classical_environment():
    """Środowisko Q-BRAIN C: CPU, RAM i opcjonalne GPU (bez wymogu GPU)."""
    return {
        "variant": VARIANT_C,
        "python": platform.python_version(),
        "platform": platform.platform(),
        "machine": platform.machine(),
        "processor": platform.processor() or None,
        "cpu_count": os.cpu_count(),
        "ram_total_mb": _ram_total_mb(),
        "gpu": _gpu_info(),
        "algorithms": "klasyczne algorytmy obliczeniowe (CPU/RAM; GPU opcjonalnie)",
    }


@dataclass
class BackendResult:
    operation: str
    backend_name: str
    variant: str
    status: str  # ok | unavailable | fallback
    used_quantum: bool = False
    fallback_used: bool = False
    quantum_hardware_available: bool = False
    elapsed_ms: float | None = None
    quality_score: float | None = None
    result: object = None
    notes: str = ""
    environment: dict = field(default_factory=dict)
    hybrid_decision: dict | None = None

    def as_dict(self):
        return {
            "operation": self.operation,
            "operation_pl": OPERATION_DESCRIPTIONS_PL.get(self.operation, self.operation),
            "backend_name": self.backend_name,
            "variant": self.variant,
            "status": self.status,
            "used_quantum": self.used_quantum,
            "fallback_used": self.fallback_used,
            "quantum_hardware_available": self.quantum_hardware_available,
            "elapsed_ms": _round(self.elapsed_ms, 3) if self.elapsed_ms is not None else None,
            "quality_score": _round(self.quality_score) if self.quality_score is not None else None,
            "result": copy.deepcopy(self.result),
            "notes": self.notes,
            "environment": copy.deepcopy(self.environment),
            "hybrid_decision": copy.deepcopy(self.hybrid_decision),
        }


class QuantumBackend(ABC):
    """Interfejs backendu dla określonych operacji Q-BRAIN Q/H."""

    name = "QuantumBackend"
    variant = VARIANT_Q
    available = False
    quantum_hardware_available = False

    def status(self):
        return {
            "backend_name": self.name,
            "variant": self.variant,
            "available": bool(self.available),
            "quantum_hardware_available": bool(self.quantum_hardware_available),
            "operations": list(QUANTUM_OPERATIONS),
            "operation_descriptions_pl": dict(OPERATION_DESCRIPTIONS_PL),
            "quantum_status": QUANTUM_STATUS,
        }

    @abstractmethod
    def optimize_weights(self, weights, targets=None, errors=None, constraints=None):
        raise NotImplementedError

    @abstractmethod
    def search_scenarios(self, scenarios, objective=None, constraints=None):
        raise NotImplementedError

    def run_operation(self, operation, **kwargs):
        if operation == "optimize_weights":
            return self.optimize_weights(**kwargs)
        if operation == "search_scenarios":
            return self.search_scenarios(**kwargs)
        raise ValueError(f"Nieznana operacja backendu: {operation}")


def _weights_to_items(weights):
    if isinstance(weights, dict):
        return [(str(k), float(v)) for k, v in weights.items()]
    return [(str(i), float(v)) for i, v in enumerate(weights or [])]


def _targets_to_map(targets, items):
    if targets is None:
        return {key: 0.5 for key, _ in items}
    if isinstance(targets, dict):
        return {key: float(targets.get(key, value)) for key, value in items}
    values = list(targets)
    return {key: float(values[i]) if i < len(values) else value for i, (key, value) in enumerate(items)}


def _weight_loss(items, targets_map, errors_map=None):
    loss = 0.0
    for key, value in items:
        target = targets_map.get(key, value)
        loss += (value - target) ** 2
        if errors_map and key in errors_map:
            loss += 0.25 * (value * float(errors_map[key])) ** 2
        loss += 0.01 * abs(value)
    return loss


def _scenario_objective(scenario):
    if not isinstance(scenario, dict):
        return float(scenario)
    if scenario.get("rejected"):
        return -1e9
    score = scenario.get("decision_score", scenario.get("score", scenario.get("objective", 0.0))) or 0.0
    risk = scenario.get("max_risk", scenario.get("risk", 0.0)) or 0.0
    terminal_risk = scenario.get("terminal_risk", 0.0) or 0.0
    uncertainty = scenario.get("avg_uncertainty", scenario.get("uncertainty", 0.0)) or 0.0
    return float(score) - 3.0 * float(risk) - 1.5 * float(terminal_risk) - 0.5 * float(uncertainty)


def _extract_scenarios(scenarios):
    if isinstance(scenarios, dict):
        if isinstance(scenarios.get("variants"), list):
            return list(scenarios["variants"])
        if isinstance(scenarios.get("scenarios"), list):
            return list(scenarios["scenarios"])
        return [scenarios]
    return list(scenarios or [])


class ClassicalBackend(QuantumBackend):
    """Q-BRAIN C: klasyczny backend CPU/RAM (GPU opcjonalnie), punkt startowy."""

    name = "ClassicalBackend"
    variant = VARIANT_C
    available = True
    quantum_hardware_available = False

    def __init__(self, environment=None):
        self.environment = environment or detect_classical_environment()

    def status(self):
        status = super().status()
        status.update({
            "available": True,
            "implemented_variant": IMPLEMENTED_VARIANT,
            "role": "punkt startowy projektu; klasyczny rdzeń pamięci, przestrzeni i logiki",
            "environment": copy.deepcopy(self.environment),
        })
        return status

    def optimize_weights(self, weights, targets=None, errors=None, constraints=None):
        """Klasyczna optymalizacja wag: deterministyczne zejście współrzędnych."""
        started = time.perf_counter()
        constraints = constraints or {}
        low = float(constraints.get("min_weight", -2.0))
        high = float(constraints.get("max_weight", 2.0))
        max_iterations = int(constraints.get("max_iterations", 12))
        items = [(key, _clamp(value, low, high)) for key, value in _weights_to_items(weights)]
        targets_map = _targets_to_map(targets, items)
        errors_map = errors if isinstance(errors, dict) else None
        initial_loss = _weight_loss(items, targets_map, errors_map)
        current = dict(items)
        steps = [0.25, 0.12, 0.06, 0.03, 0.015]
        for _ in range(max(1, max_iterations)):
            improved = False
            current_loss = _weight_loss(list(current.items()), targets_map, errors_map)
            for key in list(current.keys()):
                best_value = current[key]
                best_loss = current_loss
                for step in steps:
                    for candidate in (current[key] + step, current[key] - step):
                        candidate = _clamp(candidate, low, high)
                        trial = dict(current)
                        trial[key] = candidate
                        loss = _weight_loss(list(trial.items()), targets_map, errors_map)
                        if loss < best_loss - 1e-9:
                            best_loss = loss
                            best_value = candidate
                if best_value != current[key]:
                    current[key] = best_value
                    current_loss = best_loss
                    improved = True
            if not improved:
                break
        final_loss = _weight_loss(list(current.items()), targets_map, errors_map)
        improvement = initial_loss - final_loss
        elapsed = (time.perf_counter() - started) * 1000.0
        result = {
            "weights": {key: _round(value, 6) for key, value in current.items()},
            "initial_loss": _round(initial_loss, 6),
            "final_loss": _round(final_loss, 6),
            "loss_improvement": _round(improvement, 6),
            "weights_count": len(current),
            "method": "klasyczne zejście współrzędnych (CPU/RAM)",
            "epistemic_status": "simulation",
        }
        return BackendResult(
            operation="optimize_weights",
            backend_name=self.name,
            variant=self.variant,
            status="ok",
            used_quantum=False,
            fallback_used=False,
            quantum_hardware_available=False,
            elapsed_ms=elapsed,
            quality_score=-final_loss,
            result=result,
            notes="Q-BRAIN C wykonał operację klasycznie; wynik jest linią bazową dla Q/H.",
            environment=self.environment,
        )

    def search_scenarios(self, scenarios, objective=None, constraints=None):
        """Klasyczne przeszukiwanie scenariuszy: wyczerpująca ocena kandydatów."""
        started = time.perf_counter()
        candidates = _extract_scenarios(scenarios)
        ranked = []
        for index, scenario in enumerate(candidates):
            value = objective(scenario) if callable(objective) else _scenario_objective(scenario)
            ranked.append({
                "index": scenario.get("index", index) if isinstance(scenario, dict) else index,
                "name": scenario.get("name") if isinstance(scenario, dict) else None,
                "objective": _round(value),
                "rejected": bool(scenario.get("rejected")) if isinstance(scenario, dict) else False,
                "epistemic_status": "prediction",
            })
        ranked.sort(key=lambda item: item["objective"], reverse=True)
        best = ranked[0] if ranked else None
        elapsed = (time.perf_counter() - started) * 1000.0
        result = {
            "best": best,
            "ranking": ranked,
            "evaluated_count": len(ranked),
            "method": "klasyczne przeszukiwanie wyczerpujące (CPU/RAM)",
            "epistemic_status": "prediction",
        }
        return BackendResult(
            operation="search_scenarios",
            backend_name=self.name,
            variant=self.variant,
            status="ok",
            used_quantum=False,
            fallback_used=False,
            quantum_hardware_available=False,
            elapsed_ms=elapsed,
            quality_score=(best or {}).get("objective"),
            result=result,
            notes="Q-BRAIN C przeszukał scenariusze klasycznie; ranking jest linią bazową dla Q/H.",
            environment=self.environment,
        )


class ClassicalFallback(ClassicalBackend):
    """Klasyczny odpowiednik używany jawnie, gdy sprzęt kwantowy jest niedostępny."""

    name = "ClassicalFallback"


class QuantumBackendStub(QuantumBackend):
    """Q-BRAIN Q bez sprzętu: uczciwy stub badawczy, zero udawanych obliczeń."""

    name = "QuantumBackendStub"
    variant = VARIANT_Q
    available = False
    quantum_hardware_available = False

    def __init__(self, hardware_description=None):
        self.hardware_description = hardware_description

    def status(self):
        status = super().status()
        status.update({
            "available": False,
            "status": "unavailable",
            "reason": "brak rzeczywistego sprzętu kwantowego i algorytmów kwantowych dla operacji Q-BRAIN",
            "requires": ["rzeczywiste układy kwantowe", "algorytmy kwantowe dopasowane do operacji", "benchmark przewagi względem Q-BRAIN C"],
            "hardware_description": self.hardware_description,
            "fallback": "użyj Q-BRAIN C (ClassicalBackend) jawnie jako linii bazowej",
        })
        return status

    def _unavailable(self, operation):
        started = time.perf_counter()
        elapsed = (time.perf_counter() - started) * 1000.0
        return BackendResult(
            operation=operation,
            backend_name=self.name,
            variant=self.variant,
            status="unavailable",
            used_quantum=False,
            fallback_used=False,
            quantum_hardware_available=False,
            elapsed_ms=elapsed,
            quality_score=None,
            result=None,
            notes=(
                "Q-BRAIN Q jest niedostępny: wymaga rzeczywistego sprzętu kwantowego "
                "i algorytmów kwantowych. Nie wykonano obliczeń kwantowych."
            ),
            environment={"quantum_status": QUANTUM_STATUS, "hardware_description": self.hardware_description},
        )

    def optimize_weights(self, weights, targets=None, errors=None, constraints=None):
        return self._unavailable("optimize_weights")

    def search_scenarios(self, scenarios, objective=None, constraints=None):
        return self._unavailable("search_scenarios")

    def require_hardware(self):
        raise QuantumHardwareUnavailable(
            "Q-BRAIN Q wymaga rzeczywistego sprzętu kwantowego i algorytmów kwantowych.")


def compare_backend_results(classical_result, quantum_result):
    """Test przewagi H: jakość i czas kandydata kwantowego vs linia bazowa C."""
    classical = classical_result.as_dict() if isinstance(classical_result, BackendResult) else classical_result
    quantum = quantum_result.as_dict() if isinstance(quantum_result, BackendResult) else quantum_result
    if not quantum or quantum.get("status") != "ok" or not quantum.get("used_quantum"):
        return {
            "advantage_demonstrated": False,
            "selected_backend": classical.get("backend_name"),
            "selected_variant": VARIANT_C,
            "reason": "kandydat kwantowy niedostępny albo nie wykonał obliczeń kwantowych; zadanie zostaje klasyczne",
            "quality_delta": None,
            "quality_improvement_ratio": None,
            "time_ratio_classical_to_quantum": None,
            "classical": classical,
            "quantum": quantum,
        }
    c_quality = classical.get("quality_score")
    q_quality = quantum.get("quality_score")
    c_time = classical.get("elapsed_ms")
    q_time = quantum.get("elapsed_ms")
    quality_delta = None
    quality_ratio = None
    if c_quality is not None and q_quality is not None:
        quality_delta = _round(float(q_quality) - float(c_quality), 6)
        quality_ratio = _round(quality_delta / max(1.0, abs(float(c_quality))), 6)
    time_ratio = None
    if c_time and q_time:
        time_ratio = _round(float(c_time) / float(q_time), 4)
    quality_advantage = quality_ratio is not None and quality_ratio >= HYBRID_QUALITY_ADVANTAGE
    time_advantage = (
        time_ratio is not None and time_ratio >= HYBRID_TIME_ADVANTAGE
        and (quality_ratio is None or quality_ratio >= -HYBRID_QUALITY_TOLERANCE))
    advantage = bool(quality_advantage or time_advantage)
    return {
        "advantage_demonstrated": advantage,
        "selected_backend": quantum.get("backend_name") if advantage else classical.get("backend_name"),
        "selected_variant": VARIANT_Q if advantage else VARIANT_C,
        "reason": (
            "benchmark wykazał rzeczywistą przewagę kandydata kwantowego"
            if advantage else
            "benchmark nie wykazał rzeczywistej przewagi kandydata kwantowego; zadanie zostaje klasyczne"),
        "quality_delta": quality_delta,
        "quality_improvement_ratio": quality_ratio,
        "time_ratio_classical_to_quantum": time_ratio,
        "thresholds": {
            "quality_improvement_ratio": HYBRID_QUALITY_ADVANTAGE,
            "time_ratio": HYBRID_TIME_ADVANTAGE,
            "quality_tolerance": HYBRID_QUALITY_TOLERANCE,
        },
        "classical": classical,
        "quantum": quantum,
    }


class HybridBackend(QuantumBackend):
    """Q-BRAIN H: rdzeń klasyczny C + delegowanie do Q tylko po teście przewagi."""

    name = "HybridBackend"
    variant = VARIANT_H
    available = True

    def __init__(self, classical_backend=None, quantum_backend=None):
        self.classical = classical_backend or ClassicalBackend()
        self.quantum = quantum_backend or QuantumBackendStub()
        self.quantum_hardware_available = bool(getattr(self.quantum, "quantum_hardware_available", False))

    def status(self):
        status = super().status()
        status.update({
            "available": True,
            "classical_core": self.classical.status(),
            "quantum_candidate": self.quantum.status(),
            "classical_responsibilities": ["pamięć", "przestrzeń", "logika", "metapoznanie", "księga odpowiedzialności"],
            "delegation_policy": (
                "operacja trafia do procesora kwantowego tylko, gdy benchmark wykaże "
                "rzeczywistą przewagę jakości lub czasu względem Q-BRAIN C; przy braku "
                "sprzętu klasyczny odpowiednik jest oznaczony jako zastępczy, a przewaga = brak"),
            "advantage_thresholds": {
                "quality_improvement_ratio": HYBRID_QUALITY_ADVANTAGE,
                "time_ratio": HYBRID_TIME_ADVANTAGE,
                "quality_tolerance": HYBRID_QUALITY_TOLERANCE,
            },
        })
        return status

    def compare_operation(self, operation, **kwargs):
        classical_result = self.classical.run_operation(operation, **kwargs)
        quantum_result = self.quantum.run_operation(operation, **kwargs)
        comparison = compare_backend_results(classical_result, quantum_result)
        comparison["operation"] = operation
        comparison["operation_pl"] = OPERATION_DESCRIPTIONS_PL.get(operation, operation)
        comparison["hybrid_variant"] = VARIANT_H
        comparison["classical_baseline_variant"] = VARIANT_C
        comparison["quantum_candidate_variant"] = VARIANT_Q
        comparison["fallback_marked"] = not comparison["advantage_demonstrated"]
        return comparison

    def _run_hybrid(self, operation, state=None, register_decision=False, contract=None, **kwargs):
        comparison = self.compare_operation(operation, **kwargs)
        selected = comparison["quantum"] if comparison["advantage_demonstrated"] else comparison["classical"]
        result = BackendResult(
            operation=operation,
            backend_name=self.name,
            variant=VARIANT_H,
            status="ok" if comparison["advantage_demonstrated"] else "fallback",
            used_quantum=bool(comparison["advantage_demonstrated"]),
            fallback_used=not comparison["advantage_demonstrated"],
            quantum_hardware_available=self.quantum_hardware_available,
            elapsed_ms=selected.get("elapsed_ms"),
            quality_score=selected.get("quality_score"),
            result=selected.get("result"),
            notes=(
                "Q-BRAIN H delegował operację do kandydata kwantowego po wykazanej przewadze."
                if comparison["advantage_demonstrated"] else
                "Q-BRAIN H użył klasycznego odpowiednika Q-BRAIN C jako zastępczego; przewagi kwantowej nie wykazano."
            ),
            environment=self.classical.environment,
            hybrid_decision=comparison,
        )
        if state is not None and register_decision:
            from ..responsibility.consequence_tracker import ConsequenceTracker

            entry = ConsequenceTracker(state, contract=contract).track_backend_delegation_decision(
                operation, comparison, result.as_dict())
            result.hybrid_decision = copy.deepcopy(comparison)
            result.hybrid_decision["ledger_decision_id"] = (entry or {}).get("id")
        return result

    def optimize_weights(self, weights, targets=None, errors=None, constraints=None,
                         state=None, register_decision=False, contract=None):
        return self._run_hybrid(
            "optimize_weights", state=state, register_decision=register_decision,
            contract=contract, weights=weights, targets=targets, errors=errors,
            constraints=constraints)

    def search_scenarios(self, scenarios, objective=None, constraints=None,
                         state=None, register_decision=False, contract=None):
        return self._run_hybrid(
            "search_scenarios", state=state, register_decision=register_decision,
            contract=contract, scenarios=scenarios, objective=objective,
            constraints=constraints)


def backend_status():
    """Status wariantów C/Q/H dla raportów, benchmarków i panelu NEON-a."""
    classical = ClassicalBackend()
    quantum = QuantumBackendStub()
    hybrid = HybridBackend(classical_backend=classical, quantum_backend=quantum)
    return {
        "implemented_variant": IMPLEMENTED_VARIANT,
        "variant_plan": copy.deepcopy(VARIANT_PLAN),
        "classical_c": classical.status(),
        "quantum_q": quantum.status(),
        "hybrid_h": hybrid.status(),
        "quantum_status": QUANTUM_STATUS,
    }


def _default_weight_task():
    weights = {f"w{i}": _round(0.15 + (i % 7) * 0.09, 4) for i in range(24)}
    targets = {key: _round(0.45 + (i % 5) * 0.05, 4) for i, key in enumerate(weights)}
    return weights, targets


def _default_scenario_task():
    return [
        {"index": 0, "name": "łagodny", "decision_score": 10.2456, "max_risk": 0.2231,
         "terminal_risk": 0.2231, "avg_uncertainty": 0.2042, "rejected": False},
        {"index": 1, "name": "zrównoważony", "decision_score": 10.9097, "max_risk": 0.196,
         "terminal_risk": 0.1803, "avg_uncertainty": 0.2442, "rejected": False},
        {"index": 2, "name": "odważny", "decision_score": 10.8091, "max_risk": 0.1947,
         "terminal_risk": 0.1947, "avg_uncertainty": 0.3162, "rejected": False},
    ]


def benchmark_backends(weights=None, targets=None, scenarios=None, repetitions=3):
    """Benchmark C vs kandydat Q vs H per operacja (linia bazowa dla sprzętu Q).

    Bez sprzętu kwantowego raport jawnie oznacza: Q niedostępny, przewaga
    niewykazana, H wybiera klasyczny odpowiednik zastępczy. Wyniki C są
    punktem odniesienia dla przyszłego sprzętu kwantowego.
    """
    if weights is None:
        weights, default_targets = _default_weight_task()
        targets = targets or default_targets
    if scenarios is None:
        scenarios = _default_scenario_task()
    classical = ClassicalBackend()
    quantum = QuantumBackendStub()
    hybrid = HybridBackend(classical_backend=classical, quantum_backend=quantum)

    def timed(fn):
        times = []
        result = None
        for _ in range(max(1, int(repetitions))):
            started = time.perf_counter()
            result = fn()
            times.append((time.perf_counter() - started) * 1000.0)
        return result, {
            "mean_ms": _round(sum(times) / len(times), 3),
            "min_ms": _round(min(times), 3),
            "max_ms": _round(max(times), 3),
            "repetitions": len(times),
        }

    operations = {}
    tasks = {
        "optimize_weights": {"weights": weights, "targets": targets},
        "search_scenarios": {"scenarios": scenarios},
    }
    for operation, kwargs in tasks.items():
        classical_result, classical_timing = timed(lambda kwargs=kwargs, operation=operation: classical.run_operation(operation, **kwargs))
        quantum_result, quantum_timing = timed(lambda kwargs=kwargs, operation=operation: quantum.run_operation(operation, **kwargs))
        comparison = compare_backend_results(classical_result, quantum_result)
        hybrid_result = hybrid.run_operation(operation, **kwargs)
        operations[operation] = {
            "operation_pl": OPERATION_DESCRIPTIONS_PL[operation],
            "classical_baseline_c": {
                "backend_name": classical.name,
                "variant": VARIANT_C,
                "status": classical_result.status,
                "quality_score": classical_result.quality_score,
                "timing": classical_timing,
                "result_summary": _result_summary(operation, classical_result.result),
            },
            "quantum_candidate_q": {
                "backend_name": quantum.name,
                "variant": VARIANT_Q,
                "status": quantum_result.status,
                "quantum_hardware_available": False,
                "quality_score": quantum_result.quality_score,
                "timing": quantum_timing,
                "notes": quantum_result.notes,
            },
            "hybrid_h": {
                "backend_name": hybrid.name,
                "variant": VARIANT_H,
                "status": hybrid_result.status,
                "used_quantum": hybrid_result.used_quantum,
                "fallback_used": hybrid_result.fallback_used,
                "selected_backend": comparison["selected_backend"],
                "selected_variant": comparison["selected_variant"],
                "quality_score": hybrid_result.quality_score,
            },
            "advantage": {
                "demonstrated": comparison["advantage_demonstrated"],
                "quality_delta": comparison["quality_delta"],
                "quality_improvement_ratio": comparison["quality_improvement_ratio"],
                "time_ratio_classical_to_quantum": comparison["time_ratio_classical_to_quantum"],
                "reason": comparison["reason"],
                "explicit_no_advantage": not comparison["advantage_demonstrated"],
            },
        }
    return {
        "ok": True,
        "implemented_variant": IMPLEMENTED_VARIANT,
        "baseline_variant": VARIANT_C,
        "quantum_candidate_variant": VARIANT_Q,
        "hybrid_variant": VARIANT_H,
        "environment": classical.environment,
        "operations": operations,
        "quantum_hardware_available": False,
        "advantage_demonstrated": any(op["advantage"]["demonstrated"] for op in operations.values()),
        "honesty_note": (
            "Benchmark porównuje klasyczny odpowiednik C z deklarowaną operacją Q. "
            "Bez rzeczywistego sprzętu kwantowego Q jest niedostępny, przewaga jest "
            "jawnie niewykazana, a wyniki C są linią bazową dla przyszłego sprzętu."
        ),
    }


def _result_summary(operation, result):
    if not isinstance(result, dict):
        return {"result_type": type(result).__name__}
    if operation == "optimize_weights":
        return {
            "weights_count": result.get("weights_count"),
            "initial_loss": result.get("initial_loss"),
            "final_loss": result.get("final_loss"),
            "loss_improvement": result.get("loss_improvement"),
        }
    if operation == "search_scenarios":
        return {
            "evaluated_count": result.get("evaluated_count"),
            "best": result.get("best"),
        }
    return {"keys": sorted(result.keys())}


__all__ = [
    "QUANTUM_OPERATIONS", "OPERATION_DESCRIPTIONS_PL",
    "HYBRID_QUALITY_ADVANTAGE", "HYBRID_TIME_ADVANTAGE",
    "QuantumHardwareUnavailable", "BackendResult", "QuantumBackend",
    "ClassicalBackend", "ClassicalFallback", "QuantumBackendStub",
    "HybridBackend", "detect_classical_environment", "compare_backend_results",
    "backend_status", "benchmark_backends",
]
