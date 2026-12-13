#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Zapis i porównanie wyników benchmarków Q-BRAIN 4D.

Wyniki benchmarków są mierzalnymi dowodami działania koncepcji (zasada
fundamentalna: inteligencja oceniana mierzalnymi wynikami). Plik wyników
przechowuje historię przebiegów z metadanymi środowiska, aby porównania
między wersjami (v0.1..v1.0) były odtwarzalne i uczciwe.
"""

from __future__ import annotations

import copy
import json
import os
import platform
import sys
from datetime import datetime

RESULTS_FILENAME = "results.json"


def default_results_path():
    return os.path.join(os.path.dirname(os.path.abspath(__file__)), RESULTS_FILENAME)


def environment_info():
    return {
        "python": sys.version.split()[0],
        "platform": platform.platform(),
        "machine": platform.machine(),
    }


def _load_file(path):
    if not os.path.exists(path):
        return {"model": "Q-BRAIN 4D", "runs": []}
    with open(path, "r", encoding="utf-8") as handle:
        data = json.load(handle)
    if not isinstance(data, dict) or not isinstance(data.get("runs"), list):
        return {"model": "Q-BRAIN 4D", "runs": []}
    return data


def save_results(results, path=None):
    """Dopisuje przebieg benchmarków do pliku wyników i zwraca zapisany wpis."""
    path = path or default_results_path()
    data = _load_file(path)
    entry = {
        "run_id": f"BENCH-{len(data['runs']) + 1:04d}",
        "timestamp": datetime.now().astimezone().isoformat(timespec="seconds"),
        "environment": environment_info(),
        "results": copy.deepcopy(results),
    }
    data["runs"].append(entry)
    data["latest_run_id"] = entry["run_id"]
    with open(path, "w", encoding="utf-8") as handle:
        json.dump(data, handle, ensure_ascii=False, indent=2)
    return {"ok": True, "path": path, "run_id": entry["run_id"], "runs_total": len(data["runs"])}


def load_results(path=None):
    path = path or default_results_path()
    return _load_file(path)


def latest_results(path=None):
    data = load_results(path)
    if not data["runs"]:
        return None
    return copy.deepcopy(data["runs"][-1])


def summarize_results(results):
    """Krótkie podsumowanie przebiegu: poprawność, trafność, czas."""
    correctness = results.get("correctness") or {}
    prediction = results.get("prediction_accuracy") or {}
    performance = results.get("performance") or {}
    versions = results.get("version_comparison") or {}
    return {
        "correctness_passed": correctness.get("passed"),
        "correctness_total": correctness.get("total"),
        "correctness_all_passed": correctness.get("all_passed"),
        "prediction_mae_qbrain": prediction.get("qbrain_mae"),
        "prediction_mae_baseline": prediction.get("baseline_mae"),
        "prediction_improvement": prediction.get("improvement_vs_baseline"),
        "performance_ms": {
            name: (data or {}).get("mean_ms") for name, data in performance.items()
        },
        "versions_compared": sorted(versions.keys()),
        "release": results.get("release"),
    }


def compare_runs(path=None):
    """Porównanie przebiegów benchmarków w czasie (regresje i poprawy)."""
    data = load_results(path)
    comparisons = []
    previous = None
    for run in data["runs"]:
        summary = summarize_results(run.get("results") or {})
        comparison = {"run_id": run.get("run_id"), "timestamp": run.get("timestamp"), "summary": summary}
        if previous:
            prev = previous["summary"]
            comparison["delta_vs_previous"] = {
                "prediction_mae_qbrain": (
                    None if summary["prediction_mae_qbrain"] is None or prev["prediction_mae_qbrain"] is None
                    else round(summary["prediction_mae_qbrain"] - prev["prediction_mae_qbrain"], 4)
                ),
                "correctness_passed": (
                    None if summary["correctness_passed"] is None or prev["correctness_passed"] is None
                    else summary["correctness_passed"] - prev["correctness_passed"]
                ),
            }
        comparisons.append(comparison)
        previous = comparison
    return {"ok": True, "runs": len(comparisons), "comparisons": comparisons}


__all__ = [
    "default_results_path", "environment_info", "save_results", "load_results",
    "latest_results", "summarize_results", "compare_runs",
]
