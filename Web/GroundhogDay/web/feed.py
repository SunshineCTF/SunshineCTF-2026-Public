"""Randomised observation data for the Punxsutawney station feed.

The numbers reshuffle on every read. The date never does.
"""
import random

SKY = [
    "OVERCAST", "FLURRIES", "CLEAR", "HIGH CIRRUS",
    "LIGHT SNOW", "FREEZING FOG", "PARTLY CLOUDY",
]
ADVISORIES = [
    "Groundhog emergence nominal.",
    "Shadow cast. Winter continues.",
    "Burrow telemetry within tolerance.",
    "Rodent declined comment.",
    "Recalibrate before next cycle.",
]


def observation():
    """One randomised reading from station PUNX-1."""
    shadow = random.choice([True, True, False])
    return {
        "station": "PUNX-1",
        "authority": "Punxsutawney Orbital Weather Authority",
        # The station has reported this same date since 1993.
        "date": "FEB 2",
        "iteration": random.randint(1000, 9999),
        "temperature_f": random.randint(18, 41),
        "wind_mph": random.randint(2, 24),
        "pressure_mb": random.randint(995, 1032),
        "humidity_pct": random.randint(48, 96),
        "visibility_mi": round(random.uniform(0.4, 9.5), 1),
        "sky": random.choice(SKY),
        "shadow_seen": shadow,
        "weeks_of_winter": 6 if shadow else 0,
        "advisory": random.choice(ADVISORIES),
    }
