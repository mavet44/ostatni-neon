#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Funkcje aktywacji neuronów Q-BRAIN 4D.

Aktywacja zamienia ważoną sumę sygnałów wejściowych neuronu na jego stan
aktywacji 0..1 (lub -1..1 dla tanh). Geometria ma funkcję: neurony o różnych
rolach używają różnych aktywacji — neurony regionów i systemów pracują na
sigmoidzie (poziomy świata 0..10 -> 0..1), neurony ryzyka na progowej
aktywacji, a neurony porównawcze na tanh (odchylenia od średniej).
"""

from __future__ import annotations

import math


def sigmoid(x):
    if x >= 0:
        return 1.0 / (1.0 + math.exp(-x))
    exp_x = math.exp(x)
    return exp_x / (1.0 + exp_x)


def tanh(x):
    return math.tanh(x)


def relu(x):
    return max(0.0, float(x))


def leaky_relu(x, alpha=0.05):
    return float(x) if x >= 0 else alpha * float(x)


def linear(x):
    return float(x)


def threshold(x, threshold_value=0.5):
    return 1.0 if float(x) >= threshold_value else 0.0


def softplus(x):
    if x > 30:
        return float(x)
    return math.log1p(math.exp(x))


def softmax(values):
    if not values:
        return []
    top = max(values)
    exps = [math.exp(min(20.0, float(v) - top)) for v in values]
    total = sum(exps) or 1.0
    return [e / total for e in exps]


def sigmoid_derivative(output):
    return output * (1.0 - output)


def tanh_derivative(output):
    return 1.0 - output * output


ACTIVATIONS = {
    "sigmoid": sigmoid,
    "tanh": tanh,
    "relu": relu,
    "leaky_relu": leaky_relu,
    "linear": linear,
    "threshold": threshold,
    "softplus": softplus,
}

DERIVATIVES = {
    "sigmoid": sigmoid_derivative,
    "tanh": tanh_derivative,
}


def apply_activation(name, x):
    """Stosuje funkcję aktywacji po nazwie; nieznana nazwa -> sigmoid."""
    fn = ACTIVATIONS.get(str(name or "sigmoid").lower(), sigmoid)
    return fn(float(x))


def activation_derivative(name, output):
    fn = DERIVATIVES.get(str(name or "sigmoid").lower())
    if fn is None:
        return 1.0
    return fn(float(output))


def normalize_level(value, maximum=10.0):
    """Normalizuje poziom świata (0..10) do sygnału 0..1."""
    return max(0.0, min(1.0, float(value or 0.0) / float(maximum or 10.0)))


def normalize_fitness(fitness):
    """Fitness gatunku (~0,3..2,0) jako sygnał 0..1 wokół neutralnego 1,0."""
    return max(0.0, min(1.0, (float(fitness or 1.0) - 0.3) / 1.7))


__all__ = [
    "sigmoid", "tanh", "relu", "leaky_relu", "linear", "threshold",
    "softplus", "softmax", "sigmoid_derivative", "tanh_derivative",
    "ACTIVATIONS", "DERIVATIVES", "apply_activation", "activation_derivative",
    "normalize_level", "normalize_fitness",
]
