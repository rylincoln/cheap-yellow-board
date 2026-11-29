#include "wildlife_link.h"

#include <stdio.h>
#include <string.h>

#include "board_wifi.h"
#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "jpeg_decode.h"
#include "lvgl_port.h"
#include "ui.h"
#include "wildlife.h"
#include "wildlife_view.h"

#define POLL_MS 30000
#define WAIT_FOR_WIFI_MS 1000
#define LIST_LIMIT (64 * 1024)
#define THUMB_LIMIT (256 * 1024)
/* The camera's 4K frames run to about 3 MB. */
#define PHOTO_LIMIT (4 * 1024 * 1024)
#define TIMEOUT_MS 15000
/* esp_http_client_read fills all it's asked for, so ask for a little at a
   time: a stop is noticed between reads. */
#define READ_SIZE (16 * 1024)
#define TASK_STACK (8 * 1024)
#define TASK_PRIORITY 3

#define VIEW_BIT BIT0
#define BIRDS_BIT BIT1

/* Where each photo shows on the panel. */
#define TILE_W 132
#define TILE_H 82
#define SCREEN_W 480
#define SCREEN_H 272
#define BIRD_SIZE 156

static const char *TAG = "wildlife_link";

static char base[WILDLIFE_URL_SIZE];
static TaskHandle_t task;
static volatile int wanted_index = -1;
static int viewing = -1; /* the sighting view() is fetching, else -1 */
static volatile bool ok = true;

static uint8_t *body;
static size_t body_capacity;

static wildlife_sighting_t sightings[WILDLIFE_MAX_SIGHTINGS];
static int sighting_count;
static wildlife_bird_t birds[WILDLIFE_MAX_BIRDS];
static int bird_count;

/* Two buffers for each place a photo shows: the UI keeps drawing the last
   one given while the next decodes into the other. given is the one the UI
   has, -1 for neither. */
typedef struct {
    lv_image_dsc_t image[2];
    int given;
} photo_pair_t;

static photo_pair_t tile = {.given = -1}, viewer = {.given = -1}, bird = {.given = -1};
static char tile_url[128];
static char bird_url[96];

static lv_image_dsc_t *pair_next(photo_pair_t *pair)
{
    return &pair->image[pair->given == 0 ? 1 : 0];
}

static void pair_given(photo_pair_t *pair, const lv_image_dsc_t *image)
{
    pair->given = image == &pair->image[0] ? 0 : 1;
}

/* True when the viewer has moved on from the sighting being fetched. */
static bool view_stale(void)
{
    return viewing >= 0 && wanted_index != viewing;
}

/* GETs base + path into body, growing it up to limit. stop, if not NULL,
   ends it early with ESP_ERR_INVALID_STATE. */
static esp_err_t fetch(const char *path, size_t limit, bool (*stop)(void), size_t *length)
{
    char url[WILDLIFE_URL_SIZE + 128];
    if (!wildlife_join_url(base, path, url, sizeof(url))) {
        return ESP_ERR_INVALID_ARG;
    }
    esp_http_client_config_t config = {
        .url = url,
        .timeout_ms = TIMEOUT_MS,
        .buffer_size = 2048,
        .crt_bundle_attach = strncmp(url, "https://", 8) == 0 ? esp_crt_bundle_attach : NULL,
    };
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (client == NULL) {
        return ESP_ERR_NO_MEM;
    }
    esp_err_t result = esp_http_client_open(client, 0);
    int64_t content_length = result == ESP_OK ? esp_http_client_fetch_headers(client) : -1;
    int status = esp_http_client_get_status_code(client);
    if (result == ESP_OK && status != 200) {
        ESP_LOGW(TAG, "GET %s: HTTP %d", path, status);
        result = ESP_FAIL;
    } else if (result == ESP_OK && content_length > (int64_t)limit) {
        ESP_LOGW(TAG, "GET %s: %lld bytes is over %u", path, (long long)content_length,
                 (unsigned)limit);
        result = ESP_ERR_INVALID_SIZE;
    } else if (result == ESP_OK && content_length > (int64_t)body_capacity) {
        /* A fresh buffer, not realloc: copying the last photo across would
           need room for both. */
        heap_caps_free(body);
        body_capacity = 0;
        body = heap_caps_malloc((size_t)content_length + 1, MALLOC_CAP_SPIRAM);
        if (body == NULL) {
            ESP_LOGW(TAG, "GET %s: no room for %lld bytes", path, (long long)content_length);
            result = ESP_ERR_NO_MEM;
        } else {
            body_capacity = (size_t)content_length;
        }
    }
    *length = 0;
    while (result == ESP_OK) {
        if (stop != NULL && stop()) {
            result = ESP_ERR_INVALID_STATE;
            break;
        }
        if (*length == body_capacity) {
            if (body_capacity >= limit) {
                ESP_LOGW(TAG, "GET %s: over %u bytes", path, (unsigned)limit);
                result = ESP_ERR_INVALID_SIZE;
                break;
            }
            size_t grown = content_length > 0 ? (size_t)content_length : body_capacity * 2;
            grown = grown < 16 * 1024 ? 16 * 1024 : grown > limit ? limit : grown;
            uint8_t *bigger = heap_caps_realloc(body, grown + 1, MALLOC_CAP_SPIRAM);
            if (bigger == NULL) {
                result = ESP_ERR_NO_MEM;
                break;
            }
            body = bigger;
            body_capacity = grown;
        }
        size_t room = body_capacity - *length;
        int read = esp_http_client_read(client, (char *)body + *length,
                                        (int)(room < READ_SIZE ? room : READ_SIZE));
        if (read < 0) {
            result = ESP_FAIL;
        } else if (read == 0) {
            if (!esp_http_client_is_complete_data_received(client)) {
                ESP_LOGW(TAG, "GET %s: the reply stopped short", path);
                result = ESP_FAIL;
            }
            break;
        } else {
            *length += (size_t)read;
        }
    }
    esp_http_client_close(client);
    esp_http_client_cleanup(client);
    if (result == ESP_OK) {
        body[*length] = '\0';
    }
    return result;
}

/* Fetches path and decodes it to cover w x h into pair's free buffer. stop
   is as for fetch, and also ends the decode. */
static lv_image_dsc_t *fetch_photo(const char *path, size_t limit, photo_pair_t *pair, int w,
                                   int h, bool (*stop)(void))
{
    int64_t start = esp_timer_get_time();
    size_t length;
    esp_err_t result = fetch(path, limit, stop, &length);
    int64_t fetched = esp_timer_get_time();
    if (result == ESP_ERR_INVALID_STATE) {
        ESP_LOGI(TAG, "%s: not wanted any more; stopped after %lld ms", path,
                 (long long)(fetched - start) / 1000);
        return NULL;
    }
    if (result != ESP_OK) {
        /* A photo too big to take, or to fit, is not the gallery being
           down. */
        if (result != ESP_ERR_NO_MEM) {
            ok = result == ESP_ERR_INVALID_SIZE;
        }
        return NULL;
    }
    ok = true;
    lv_image_dsc_t *image = pair_next(pair);
    result = jpeg_decode_rgb565(body, length, w, h, stop, image);
    if (result == ESP_ERR_INVALID_STATE) {
        ESP_LOGI(TAG, "%s: not wanted any more; decode stopped", path);
        return NULL;
    }
    ESP_LOGI(TAG, "%s: %u bytes, fetched in %lld ms, decoded in %lld ms", path,
             (unsigned)length, (long long)(fetched - start) / 1000,
             (long long)(esp_timer_get_time() - fetched) / 1000);
    return result == ESP_OK ? image : NULL;
}

static void give_list(void)
{
    lvgl_port_lock();
    ui_set_sightings(sightings, sighting_count, birds, bird_count, ok);
    lvgl_port_unlock();
}

static void poll_gallery(void)
{
    size_t length;
    if (fetch("/frame/wildlife", LIST_LIMIT, NULL, &length) != ESP_OK) {
        ok = false;
        give_list(); /* the last list, marked offline */
        return;
    }
    int count = wildlife_parse_sightings((const char *)body, length, sightings,
                                         WILDLIFE_MAX_SIGHTINGS);
    int birds_found = wildlife_parse_birds((const char *)body, length, birds, WILDLIFE_MAX_BIRDS);
    ok = count >= 0 && birds_found >= 0;
    if (!ok) {
        ESP_LOGW(TAG, "The gallery's reply didn't parse");
        give_list();
        return;
    }
    sighting_count = count;
    bird_count = birds_found;
    give_list();

    if (sighting_count > 0 && strcmp(sightings[0].thumb_url, tile_url) != 0) {
        char url[sizeof(tile_url)];
        snprintf(url, sizeof(url), "%s", sightings[0].thumb_url);
        const lv_image_dsc_t *image = fetch_photo(url, THUMB_LIMIT, &tile, TILE_W, TILE_H, NULL);
        if (image != NULL) {
            snprintf(tile_url, sizeof(tile_url), "%s", url);
            pair_given(&tile, image);
            lvgl_port_lock();
            ui_set_photo(0, UI_PHOTO_TILE, image);
            lvgl_port_unlock();
        }
    }
}

static bool superseded(int index)
{
    return wanted_index != index;
}

static void view(int index)
{
    if (index < 0 || index >= sighting_count) {
        return;
    }
    wildlife_sighting_t s = sightings[index];
    /* A swipe while this one loads stops its fetch or decode, so the next
       sighting's thumbnail isn't kept waiting. */
    viewing = index;
    /* The thumbnail at screen size first, in a quarter second, while the
       photo takes seconds; the tile's thumbnail would be stretched 3x. */
    const lv_image_dsc_t *image =
        fetch_photo(s.thumb_url, THUMB_LIMIT, &viewer, SCREEN_W, SCREEN_H, view_stale);
    if (image != NULL && !superseded(index)) {
        pair_given(&viewer, image);
        lvgl_port_lock();
        ui_set_photo(index, UI_PHOTO_STAND_IN, image);
        lvgl_port_unlock();
    }
    if (!superseded(index) && s.image_url[0] != '\0') {
        image = fetch_photo(s.image_url, PHOTO_LIMIT, &viewer, SCREEN_W, SCREEN_H, view_stale);
        if (image != NULL && !superseded(index)) {
            pair_given(&viewer, image);
            lvgl_port_lock();
            ui_set_photo(index, UI_PHOTO_FULL, image);
            lvgl_port_unlock();
        }
    }
    viewing = -1;
}

static void view_birds(void)
{
    if (bird_count == 0 || birds[0].photo_url[0] == '\0' ||
        (bird.given >= 0 && strcmp(birds[0].photo_url, bird_url) == 0)) {
        return;
    }
    char url[sizeof(bird_url)];
    snprintf(url, sizeof(url), "%s", birds[0].photo_url);
    const lv_image_dsc_t *image =
        fetch_photo(url, THUMB_LIMIT, &bird, BIRD_SIZE, BIRD_SIZE, NULL);
    if (image != NULL) {
        snprintf(bird_url, sizeof(bird_url), "%s", url);
        pair_given(&bird, image);
        lvgl_port_lock();
        ui_set_photo(-1, UI_PHOTO_FULL, image);
        lvgl_port_unlock();
    }
}

static void run(void *argument)
{
    (void)argument;
    while (!board_wifi_connected()) {
        vTaskDelay(pdMS_TO_TICKS(WAIT_FOR_WIFI_MS));
    }
    int64_t next_poll = 0;
    while (true) {
        int64_t now = esp_timer_get_time() / 1000;
        if (now >= next_poll) {
            if (board_wifi_connected()) {
                poll_gallery();
            }
            next_poll = esp_timer_get_time() / 1000 + POLL_MS;
            continue;
        }
        uint32_t events = 0;
        xTaskNotifyWait(0, UINT32_MAX, &events, pdMS_TO_TICKS(next_poll - now));
        /* A request that comes in while one runs is taken on the next pass. */
        while (events & (VIEW_BIT | BIRDS_BIT)) {
            if (events & VIEW_BIT) {
                view(wanted_index);
            }
            if (events & BIRDS_BIT) {
                view_birds();
            }
            events = ulTaskNotifyValueClear(NULL, UINT32_MAX);
        }
    }
}

esp_err_t wildlife_link_start(const char *base_url)
{
    snprintf(base, sizeof(base), "%s", base_url);
    if (base[0] == '\0') {
        ok = false;
        give_list();
        return ESP_OK;
    }
    if (xTaskCreatePinnedToCore(run, "wildlife", TASK_STACK, NULL, TASK_PRIORITY, &task, 0) !=
        pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

void wildlife_link_view_sighting(int index)
{
    wanted_index = index;
    if (task != NULL) {
        xTaskNotify(task, VIEW_BIT, eSetBits);
    }
}

void wildlife_link_view_birds(void)
{
    if (task != NULL) {
        xTaskNotify(task, BIRDS_BIT, eSetBits);
    }
}

bool wildlife_link_ok(void)
{
    return ok;
}
