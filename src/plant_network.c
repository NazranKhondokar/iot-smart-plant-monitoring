#include "plant_network.h"
#include "plant_config.h"
#include "plant_state.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include "esp_event.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "nvs_flash.h"

static const char *TAG = "network";
static httpd_handle_t server;

static void number_or_null(char *buffer, size_t size, bool valid, float number)
{
    if (valid) {
        snprintf(buffer, size, "%.2f", number);
    } else {
        snprintf(buffer, size, "null");
    }
}

static esp_err_t status_handler(httpd_req_t *request)
{
    const plant_state_t state = plant_get_state();
    char raw[16] = "null", moisture[24], temperature[24], humidity[24], light[24];
    if (state.soil_raw_valid) {
        snprintf(raw, sizeof(raw), "%d", state.soil_raw);
    }
    number_or_null(moisture, sizeof(moisture), state.soil_valid, state.soil_percent);
    number_or_null(temperature, sizeof(temperature), state.air_valid, state.temperature_c);
    number_or_null(humidity, sizeof(humidity), state.air_valid, state.humidity_percent);
    number_or_null(light, sizeof(light), state.light_valid, state.light_lux);

    char body[512];
    snprintf(body, sizeof(body),
        "{\"api_version\":1,\"uptime_ms\":%" PRIu64 ",\"soil_raw\":%s,"
        "\"soil_moisture_percent\":%s,\"temperature_c\":%s,\"humidity_percent\":%s,"
        "\"light_lux\":%s,\"water_available\":%s,\"pump_enabled\":%s,"
        "\"pump_on\":%s,\"fan_enabled\":%s,\"fan_on\":%s,\"cooldown_remaining_ms\":%" PRIu64 "}",
        state.uptime_ms, raw, moisture, temperature, humidity, light,
        !state.water_valid ? "null" : state.water_available ? "true" : "false",
        PLANT_ENABLE_PUMP ? "true" : "false", state.pump_on ? "true" : "false",
        PLANT_ENABLE_FAN ? "true" : "false", state.fan_on ? "true" : "false",
        state.cooldown_remaining_ms);
    httpd_resp_set_type(request, "application/json");
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    return httpd_resp_sendstr(request, body);
}

static esp_err_t watering_handler(httpd_req_t *request)
{
    char expected[128], actual[128];
    const size_t token_length = strlen(PLANT_API_TOKEN);
    if (token_length < 16 || token_length > sizeof(expected) - sizeof("Bearer ")) {
        return httpd_resp_send_err(request, HTTPD_403_FORBIDDEN, "Manual watering is disabled");
    }
    snprintf(expected, sizeof(expected), "Bearer %s", PLANT_API_TOKEN);
    if (httpd_req_get_hdr_value_str(request, "Authorization", actual, sizeof(actual)) != ESP_OK ||
        strcmp(expected, actual) != 0) {
        return httpd_resp_send_err(request, HTTPD_401_UNAUTHORIZED, "Invalid authorization");
    }
    if (request->content_len != 0) {
        return httpd_resp_send_err(request, HTTPD_400_BAD_REQUEST, "Use an empty request body");
    }
    httpd_resp_set_type(request, "application/json");
    if (!plant_request_watering()) {
        httpd_resp_set_status(request, "409 Conflict");
        return httpd_resp_sendstr(request, "{\"accepted\":false,\"reason\":\"watering_interlock\"}");
    }
    httpd_resp_set_status(request, "202 Accepted");
    return httpd_resp_sendstr(request, "{\"accepted\":true}");
}

static void start_http_server(void)
{
    if (server) {
        return;
    }
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    if (httpd_start(&server, &config) != ESP_OK) {
        ESP_LOGE(TAG, "HTTP server failed to start");
        return;
    }
    const httpd_uri_t status = {
        .uri = "/api/v1/status", .method = HTTP_GET, .handler = status_handler,
    };
    const httpd_uri_t water = {
        .uri = "/api/v1/water", .method = HTTP_POST, .handler = watering_handler,
    };
    if (httpd_register_uri_handler(server, &status) != ESP_OK ||
        httpd_register_uri_handler(server, &water) != ESP_OK) {
        httpd_stop(server);
        server = NULL;
        ESP_LOGE(TAG, "HTTP endpoint registration failed");
    }
}

static void network_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && (id == WIFI_EVENT_STA_START || id == WIFI_EVENT_STA_DISCONNECTED)) {
        esp_wifi_connect();
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        const ip_event_got_ip_t *event = data;
        ESP_LOGI(TAG, "API: http://" IPSTR "/api/v1/status", IP2STR(&event->ip_info.ip));
        start_http_server();
    }
}

void plant_network_start(void)
{
    if (strlen(PLANT_WIFI_SSID) == 0) {
        ESP_LOGI(TAG, "Offline mode. Configure Wi-Fi to enable the Android API.");
        return;
    }
    if (strlen(PLANT_WIFI_SSID) > 32 || strlen(PLANT_WIFI_PASSWORD) > 63) {
        ESP_LOGE(TAG, "Invalid Wi-Fi credentials length; continuing offline");
        return;
    }
    if (nvs_flash_init() != ESP_OK || esp_netif_init() != ESP_OK ||
        esp_event_loop_create_default() != ESP_OK) {
        ESP_LOGE(TAG, "Network initialization failed; continuing offline");
        return;
    }
    if (!esp_netif_create_default_wifi_sta()) {
        ESP_LOGE(TAG, "Cannot create Wi-Fi interface");
        return;
    }
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    wifi_config_t config = {0};
    memcpy(config.sta.ssid, PLANT_WIFI_SSID, strlen(PLANT_WIFI_SSID));
    memcpy(config.sta.password, PLANT_WIFI_PASSWORD, strlen(PLANT_WIFI_PASSWORD));
    if (esp_wifi_init(&init) != ESP_OK || esp_wifi_set_storage(WIFI_STORAGE_RAM) != ESP_OK ||
        esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, network_event, NULL) != ESP_OK ||
        esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, network_event, NULL) != ESP_OK ||
        esp_wifi_set_mode(WIFI_MODE_STA) != ESP_OK || esp_wifi_set_config(WIFI_IF_STA, &config) != ESP_OK ||
        esp_wifi_start() != ESP_OK) {
        ESP_LOGE(TAG, "Wi-Fi setup failed; continuing offline");
    }
}
