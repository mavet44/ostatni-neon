"""Silnik czasu Q-BRAIN 4D: oś czasu, retrospekcja i predykcja w zmiennej t."""

from .prediction import Prediction, forecast, project_emergent_pressure, project_variants, simulate_deed, species_region_affinity
from .retrospection import Retrospection, compare_snapshots, historical_region_slopes, past_projection_accuracy, region_history, retrospection_report, species_history, trend_report
from .temporal_state import TemporalState, complete_snapshots, current_t, latest_snapshot, snapshot_at_generation, time_context, timeline_entries, timeline_span, timeline_view

__all__ = [
    "Prediction", "forecast", "project_emergent_pressure", "project_variants",
    "simulate_deed", "species_region_affinity", "Retrospection",
    "compare_snapshots", "historical_region_slopes", "past_projection_accuracy",
    "region_history", "retrospection_report", "species_history", "trend_report",
    "TemporalState", "complete_snapshots", "current_t", "latest_snapshot",
    "snapshot_at_generation", "time_context", "timeline_entries",
    "timeline_span", "timeline_view",
]
