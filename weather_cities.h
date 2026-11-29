#ifndef DESK_WEATHER_CITIES_H
#define DESK_WEATHER_CITIES_H

#define WEATHER_CITY_PREF "/var/upgrade/desk-clock-city"

struct weather_city {
    const char *name, *latitude, *longitude;
};

/* Preset order also determines the value stored in WEATHER_CITY_PREF. */
static const struct weather_city weather_cities[] = {
#define WEATHER_CITY(name, latitude, longitude) {name, latitude, longitude},
#include "weather_cities.def"
#undef WEATHER_CITY
};

enum { WEATHER_CITY_COUNT = sizeof(weather_cities) / sizeof(weather_cities[0]) };

#endif
