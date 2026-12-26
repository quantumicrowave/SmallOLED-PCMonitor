/*
 * SmallOLED-PCMonitor - Reading what Home Assistant sends
 *
 * Bambu Lab entity names, text for a CP437 font, durations and timestamps.
 * No Arduino dependencies, so it also compiles on a PC.
 */

#pragma once

#include <stdint.h>
#include <stdio.h>
#include <string.h>

// ---------- Bambu Lab integration (greghesp/ha-bambulab) ----------

enum HaPrinterField : uint8_t {
  HP_STATUS = 0,
  HP_STAGE,
  HP_PROGRESS,
  HP_REMAINING,
  HP_LAYER,
  HP_LAYERS,
  HP_TASK,
  HP_NOZZLE,
  HP_BED,
  HP_FIELDS,
};

// Entity ids are "<device>_<name>", and the name part is written in the language
// Home Assistant was set to when the printer was added. Generated from the
// integration's translations for the languages Home Assistant builds ids in (Danish
// calls the status sensor the same as English does, so it cannot be told apart).
static const char* const HA_PRINTER_NAMES[][HP_FIELDS] = {
    {"print_status", "current_stage", "print_progress", "remaining_time", "current_layer", "total_layer_count", "task_name", "nozzle_temperature", "bed_temperature"},  // en
    {"estado_de_la_impresion", "estado_actual", "progreso_de_la_impresion", "tiempo_restante", "capa_actual", "cantidad_total_de_capas", "nombre_de_la_tarea", "temperatura_de_la_boquilla", "temperatura_de_la_cama"},  // es
    {"estat_de_la_impressio", "estat_actual", "progres_de_la_impressio", "temps_restant", "capa_actual", "quantitat_total_de_capes", "nom_de_la_tasca", "temperatura_del_broquet", "temperatura_del_llit"},  // ca
    {"stav_tisku", "aktualni_faze", "prubeh_tisku", "zbyvajici_cas", "aktualni_vrstva", "celkovy_pocet_vrstev", "nazev_ulohy", "teplota_trysky", "teplota_podlozky"},  // cs
    {"druckstatus", "aktueller_arbeitsschritt", "druckfortschritt", "verbleibende_zeit", "aktuelle_schicht", "gesamtzahl_der_schichten", "name_der_aufgabe", "temperatur_der_duse", "druckbetttemperatur"},  // de
    {"etat_de_l_impression", "etape_actuelle", "progression_de_l_impression", "temps_restant", "couche_actuelle", "nombre_total_de_couches", "nom_de_la_tache", "temperature_de_la_buse", "temperature_du_lit"},  // fr
    {"stato_di_stampa", "fase_corrente", "progressi_di_stampa", "tempo_rimanente", "strato_corrente", "livelli_totali", "nome_attivita", "temperatura_ugello", "temperatura_piatto"},  // it
    {"printstatus", "huidige_fase", "printvoortgang", "resterende_tijd", "huidige_laag", "hoeveelheid_lagen", "taaknaam", "nozzle_temperatuur", "bedtemperatuur"},  // nl
    {"status_druku", "aktualny_stan", "postep_drukowania", "pozostaly_czas", "aktualna_warstwa", "laczna_liczba_warstw", "nazwa_zadania", "temperatura_dyszy", "temperatura_stolu"},  // pl
    {"status_da_impressao", "fase_atual", "progresso_da_impressao", "tempo_restante", "camada_atual", "numero_total_de_camadas", "nome_da_tarefa", "temperatura_do_bico", "temperatura_da_mesa"},  // pt-br
    {"estado_da_impressao", "etapa_atual", "progresso_de_impressao", "tempo_restante", "camada_atual", "total_de_camadas", "nome_da_tarefa", "temperatura_do_nozzle", "temperatura_da_base"},  // pt
    {"stav_tlace", "aktualny_stav", "priebeh_tlace", "ostavajuci_cas", "aktualna_vrstva", "celkovy_pocet_vrstiev", "nazov_ulohy", "teplota_trysky", "teplota_podlozky"},  // sk
    {"baski_durumu", "gecerli_asama", "baski_ilerlemesi", "kalan_sure", "gecerli_katman", "toplam_katman_sayisi", "gorev_adi", "nozul_sicakligi", "tabla_sicakligi"},  // tr
};

// Builds the id of another sensor of the same printer from its print status
// sensor. False when the given id does not end in a known print status name.
inline bool haPrinterEntity(const char* statusEntity, HaPrinterField field, char* out, size_t size) {
  size_t len = strlen(statusEntity);
  for (const auto& names : HA_PRINTER_NAMES) {
    size_t n = strlen(names[HP_STATUS]);
    if (len <= n || strcmp(statusEntity + len - n, names[HP_STATUS])) continue;
    char before = statusEntity[len - n - 1];
    if (before != '_' && before != '.') continue;
    int w = snprintf(out, size, "%.*s%s", (int)(len - n), statusEntity, names[field]);
    return w > 0 && w < (int)size;
  }
  return false;
}

// "changing_filament" -> "Changing filament"
inline void haHumanize(char* s) {
  if (*s >= 'a' && *s <= 'z') *s -= 32;
  for (; *s; s++) if (*s == '_') *s = ' ';
}

// Minutes from a duration sensor; the user picks its unit in Home Assistant
inline float haToMinutes(float value, const char* unit) {
  if (!unit) return value;
  if (!strcmp(unit, "h")) return value * 60;
  if (!strcmp(unit, "s")) return value / 60;
  if (!strcmp(unit, "d")) return value * 1440;
  return value;
}

// ---------- Text ----------

// The panel font is CP437, whose accented letters sit below 176 (codes above
// that are shifted by one in the Adafruit font, so none of those are used).
// Letters it lacks lose their accent, anything else becomes a single '?'.
inline void haDisplayText(const char* in, char* out, size_t size) {
  static const uint8_t LATIN1[64] = {
      'A', 'A', 'A', 'A', 0x8E, 0x8F, 0x92, 0x80, 'E', 0x90, 'E', 'E', 'I', 'I', 'I', 'I',
      'D', 0xA5, 'O', 'O', 'O', 'O', 0x99, 'x', 'O', 'U', 'U', 'U', 0x9A, 'Y', 'P', 's',
      0x85, 0xA0, 0x83, 'a', 0x84, 0x86, 0x91, 0x87, 0x8A, 0x82, 0x88, 0x89, 0x8D, 0xA1, 0x8C, 0x8B,
      'd', 0xA4, 0x95, 0xA2, 0x93, 'o', 0x94, '/', 'o', 0x97, 0xA3, 0x96, 0x81, 'y', 'p', 0x98};
  // U+0100 to U+017F
  static const char LATIN_A[] =
      "AaAaAaCcCcCcCcDdDdEeEeEeEeEeGgGgGgGgHhHhIiIiIiIiIiIiJjKkkLlLlLlLlLlNnNnNnnNnOoOoOoOo"
      "RrRrRrSsSsSsSsTtTtTtUuUuUuUuUuUuWwYyYZzZzZzs";
  size_t o = 0;
  bool lastUnknown = false;
  auto put = [&](uint8_t c) { if (o + 1 < size) out[o++] = (char)c; };
  const uint8_t* p = (const uint8_t*)in;
  while (*p) {
    uint32_t cp = *p++;
    int extra = cp >= 0xF0 ? 3 : cp >= 0xE0 ? 2 : cp >= 0xC0 ? 1 : 0;
    if (extra) cp &= 0x3F >> extra;
    while (extra-- && (*p & 0xC0) == 0x80) cp = (cp << 6) | (*p++ & 0x3F);
    bool unknown = false;
    if (cp < 0x20 || cp == 0xA0) put(' ');
    else if (cp < 0x7F) put((uint8_t)cp);
    else if (cp == 0xA1) put(0xAD);
    else if (cp == 0xBF) put(0xA8);
    else if (cp >= 0xC0 && cp <= 0xFF) put(LATIN1[cp - 0xC0]);
    else if (cp >= 0x100 && cp <= 0x17F) put((uint8_t)LATIN_A[cp - 0x100]);
    else if (cp >= 0x300 && cp <= 0x36F) continue;  // combining accent
    else if (cp >= 0x200B && cp <= 0x200F) continue;  // zero width
    else if (cp == 0x2018 || cp == 0x2019 || cp == 0xB4) put('\'');
    else if (cp == 0x201C || cp == 0x201D) put('"');
    else if (cp >= 0x2010 && cp <= 0x2015) put('-');
    else if (cp == 0x2022 || cp == 0xB7) put('-');
    else if (cp == 0x2026) { put('.'); put('.'); put('.'); }
    else unknown = true;
    if (unknown && !lastUnknown) put('?');
    lastUnknown = unknown;
  }
  out[o] = '\0';
}

// ---------- Time ----------

// Seconds since 1970 of "2026-12-26T13:33:41.32+00:00", 0 when it is not one
inline int64_t haParseTime(const char* s) {
  int y, mo, d, h, mi, se;
  if (!s || sscanf(s, "%d-%d-%dT%d:%d:%d", &y, &mo, &d, &h, &mi, &se) != 6) return 0;
  if (mo < 1 || mo > 12) return 0;
  int off = 0;
  if (strlen(s) > 19) {
    const char* z = strpbrk(s + 19, "+-");
    int oh, om;
    if (z && sscanf(z + 1, "%d:%d", &oh, &om) == 2) off = (oh * 60 + om) * (*z == '-' ? -60 : 60);
  }
  // Days since 1970-01-01, counting years from March
  y -= mo <= 2;
  int64_t era = y / 400;
  int yoe = (int)(y - era * 400);
  int doy = (153 * (mo + (mo > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  int64_t days = era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
  return days * 86400 + h * 3600 + mi * 60 + se - off;
}

// True inside [start, end), in minutes since midnight. The span may cross
// midnight; equal times mean the whole day.
inline bool haInWindow(int now, int start, int end) {
  if (start == end) return true;
  return start < end ? now >= start && now < end : now >= start || now < end;
}

inline bool haParseClock(const char* s, uint16_t* minutes) {
  int h, m;
  if (!s || sscanf(s, "%d:%d", &h, &m) != 2 || h < 0 || h > 23 || m < 0 || m > 59) return false;
  *minutes = (uint16_t)(h * 60 + m);
  return true;
}
