#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <errno.h>
#include <sys/stat.h>

#define SESSION_DIR "/var/www/html/photogallery/webroot/sessions/"
#define MAX_COOKIE_LEN 256

void print_http_header(const char *set_cookie) {
    printf("Content-Type: text/html\r\n");
    if (set_cookie)
        printf("Set-Cookie: SESSION=; Max-Age=0; Path=/; HttpOnly\r\n");
    printf("Status: 302 Found\r\n");
    printf("Location: /index.html\r\n\r\n");
}

int main(void) {
    char *cookie = getenv("HTTP_COOKIE");
    if (!cookie) {
        print_http_header("clear");
        return 0;
    }

    // Parse SESSION=xyz
    char session_id[MAX_COOKIE_LEN] = {0};
    char *start = strstr(cookie, "SESSION=");
    if (start) {
        start += strlen("SESSION=");
        char *end = strchr(start, ';');
        size_t len = end ? (size_t)(end - start) : strlen(start);
        if (len < sizeof(session_id)) {
            strncpy(session_id, start, len);
            session_id[len] = '\0';
        }
    }

    // Delete session file
    if (strlen(session_id) > 0) {
        char path[512];
        snprintf(path, sizeof(path), "%s%s", SESSION_DIR, session_id);
        unlink(path);  // ignore errors
    }

    // Send redirect with cookie clear
    print_http_header("clear");

    return 0;
}
