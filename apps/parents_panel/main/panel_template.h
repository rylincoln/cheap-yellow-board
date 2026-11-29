/* The body the panel POSTs to Home Assistant's /api/template every 15 s.

   The template finds each role's entity by its label, cyd_<role>, and
   answers one JSON object, which panel_model_parse reads:

     {"parents_battery": {"e": "<entity>", "s": "99", "age": 39}, ...,
      "parents_outlook": {..., "dawn": 93, "floor": 15, "nights": 0},
      "now": "2026-11-29T09:35:12.556437-07:00", "sun": "above_horizon"}

   "age" is seconds since HA last heard from the entity. A role whose label
   is on no entity is left out. The roles come from PANEL_ROLES; the Jinja
   uses only single quotes, so it sits in the JSON string as it is, and
   tojson writes the reply, so the reply is always well-formed. */
#pragma once

#include "panel_model.h"

#define PANEL_TEMPLATE_ROLE(name) "'" #name "',"

static const char PANEL_TEMPLATE_BODY[] =
    "{\"template\":\""
    "{%- set extras = {"
    "'parents_outlook': {'dawn': 'projected_dawn_soc', 'nights': 'nights_recorded',"
    " 'floor': 'reserve_floor'}} -%}"
    "{%- set ns = namespace(out={}) -%}"
    "{%- for role in [" PANEL_ROLES(PANEL_TEMPLATE_ROLE) "] -%}"
    "{%- set ids = label_entities('cyd_' ~ role) -%}"
    "{%- set st = states[ids[0]] if ids else none -%}"
    "{%- if st is not none -%}"
    "{%- set item = namespace(v={'e': st.entity_id, 's': st.state,"
    " 'age': (as_timestamp(now()) - as_timestamp(st.last_reported)) | int}) -%}"
    "{%- for key, attribute in extras.get(role, {}).items() -%}"
    "{%- set item.v = dict(item.v, **{key: st.attributes.get(attribute)}) -%}"
    "{%- endfor -%}"
    "{%- set ns.out = dict(ns.out, **{role: item.v}) -%}"
    "{%- endif -%}"
    "{%- endfor -%}"
    "{{ dict(ns.out, now=now().isoformat(), sun=states('sun.sun')) | tojson }}"
    "\"}";
