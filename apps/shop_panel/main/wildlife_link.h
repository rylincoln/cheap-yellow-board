/* The wildlife camera gallery: its sightings and birds every 30 s, the
   newest sighting's thumbnail for the home tile, and the photos the viewer
   and the birds page ask for. Each photo is fetched whole into PSRAM, then
   decoded at the size it shows. */
#pragma once

#include <stdbool.h>

#include "esp_err.h"

/* base_url is the gallery's address, such as "http://192.168.1.20:8080";
   "" leaves the camera tile empty. */
esp_err_t wildlife_link_start(const char *base_url);
/* The viewer opened sighting index (in the list last given to the UI): its
   thumbnail, then its full photo. A newer request drops this one. */
void wildlife_link_view_sighting(int index);
/* The birds page opened: the newest bird's species photo. */
void wildlife_link_view_birds(void);
/* The gallery answered the last request. */
bool wildlife_link_ok(void);
