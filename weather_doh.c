#include <arpa/inet.h>
#include <errno.h>
#include <string.h>
#include <sys/socket.h>

#include "mbedtls/ctr_drbg.h"
#include "mbedtls/entropy.h"
#include "mbedtls/ssl.h"
#include "mbedtls/x509_crt.h"
#include "weather_doh_roots.h"

#define DOH_HOST "dns.google"

static int tls_send(void *socket, const unsigned char *buffer, size_t length)
{
    int count = send(*(int *)socket, buffer, length, MSG_NOSIGNAL);
    if (count >= 0) return count;
    return errno == EINTR ? MBEDTLS_ERR_SSL_WANT_WRITE : MBEDTLS_ERR_SSL_TIMEOUT;
}

static int tls_receive(void *socket, unsigned char *buffer, size_t length)
{
    int count = recv(*(int *)socket, buffer, length, 0);
    if (count >= 0) return count;
    return errno == EINTR ? MBEDTLS_ERR_SSL_WANT_READ : MBEDTLS_ERR_SSL_TIMEOUT;
}

static unsigned dns_word(const unsigned char *p)
{
    return (p[0] << 8) | p[1];
}

/* Skip an uncompressed DNS name or its final compression pointer. */
static const unsigned char *skip_name(const unsigned char *p, const unsigned char *end)
{
    while (p < end) {
        unsigned length = *p++;
        if (!length) return p;
        if ((length & 0xc0) == 0xc0) return p < end ? p + 1 : NULL;
        if (length > 63 || length > (size_t)(end - p)) break;
        p += length;
    }
    return NULL;
}

static int read_answer(const char *response, size_t size, struct in_addr *address)
{
    if (strncmp(response, "HTTP/1.0 200 ", 13) && strncmp(response, "HTTP/1.1 200 ", 13)) return -1;
    const char *separator = strstr(response, "\r\n\r\n");
    if (!separator) return -1;
    const unsigned char *dns = (const unsigned char *)separator + 4;
    const unsigned char *end = (const unsigned char *)response + size;
    if (end - dns < 12 || (dns[2] & 0x82) != 0x80 || (dns[3] & 0x0f) || dns_word(dns + 4) != 1)
        return -1;
    const unsigned char *p = skip_name(dns + 12, end);
    if (!p || end - p < 4 || dns_word(p) != 1 || dns_word(p + 2) != 1) return -1;
    p += 4;
    const unsigned answers = dns_word(dns + 6);
    for (unsigned i = 0; i < answers; ++i) {
        p = skip_name(p, end);
        if (!p || end - p < 10) return -1;
        const unsigned length = dns_word(p + 8);
        if (length > (size_t)(end - p - 10)) return -1;
        if (dns_word(p) == 1 && dns_word(p + 2) == 1 && length == sizeof(address->s_addr)) {
            memcpy(&address->s_addr, p + 10, length);
            return 0;
        }
        p += 10 + length;
    }
    return -1;
}

/* fd is a weather-owned socket connected to Google Public DNS over TCP/443. */
int desk_weather_doh(int fd, struct in_addr *address)
{
    static const unsigned char request[] =
        "GET /resolve?name=api.open-meteo.com&type=A&ct=application/dns-message&edns_client_subnet=0.0.0.0/0 HTTP/1.0\r\n"
        "Host: " DOH_HOST "\r\nConnection: close\r\n\r\n";
    mbedtls_ssl_context ssl;
    mbedtls_ssl_config config;
    mbedtls_entropy_context entropy;
    mbedtls_ctr_drbg_context random;
    mbedtls_x509_crt roots;
    mbedtls_ssl_init(&ssl);
    mbedtls_ssl_config_init(&config);
    mbedtls_entropy_init(&entropy);
    mbedtls_ctr_drbg_init(&random);
    mbedtls_x509_crt_init(&roots);

    int result = -1;
    if (mbedtls_x509_crt_parse(&roots, weather_doh_roots, sizeof(weather_doh_roots)) != 0 ||
        mbedtls_ctr_drbg_seed(&random, mbedtls_entropy_func, &entropy, NULL, 0) != 0 ||
        mbedtls_ssl_config_defaults(&config, MBEDTLS_SSL_IS_CLIENT,
                                    MBEDTLS_SSL_TRANSPORT_STREAM, MBEDTLS_SSL_PRESET_DEFAULT) != 0)
        goto done;
    mbedtls_ssl_conf_ca_chain(&config, &roots, NULL);
    mbedtls_ssl_conf_authmode(&config, MBEDTLS_SSL_VERIFY_REQUIRED);
    mbedtls_ssl_conf_rng(&config, mbedtls_ctr_drbg_random, &random);
    if (mbedtls_ssl_setup(&ssl, &config) != 0 || mbedtls_ssl_set_hostname(&ssl, DOH_HOST) != 0) goto done;
    mbedtls_ssl_set_bio(&ssl, &fd, tls_send, tls_receive, NULL);
    if (mbedtls_ssl_handshake(&ssl) != 0 || mbedtls_ssl_write(&ssl, request, sizeof(request) - 1) != sizeof(request) - 1)
        goto done;

    char response[4096];
    size_t used = 0;
    while (used < sizeof(response) - 1) {
        int count = mbedtls_ssl_read(&ssl, (unsigned char *)response + used, sizeof(response) - used - 1);
        if (count <= 0) break;
        used += count;
    }
    response[used] = '\0';
    result = read_answer(response, used, address);

done:
    mbedtls_ssl_free(&ssl);
    mbedtls_ssl_config_free(&config);
    mbedtls_x509_crt_free(&roots);
    mbedtls_ctr_drbg_free(&random);
    mbedtls_entropy_free(&entropy);
    return result;
}
