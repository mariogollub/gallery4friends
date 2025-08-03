#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define SESSION_DIR "/var/www/html/photogallery/webroot/sessions/"
#define SESSION_ID_LENGTH 64
#define SESSION_COOKIE_NAME "SESSION="

void print_json(int valid) {
    puts("Content-Type: application/json\n");
    if (valid) {
        puts("{\"valid\":true}");
    } else {
        puts("{\"valid\":false}");
    }
}

int main(void) {
    char *cookie = getenv("HTTP_COOKIE");
    char session_id[SESSION_ID_LENGTH + 1] = {0};

    if (!cookie) {
        print_json(0);
        return 0;
    }

    // Find cookie value
    char *start = strstr(cookie, SESSION_COOKIE_NAME);
    if (!start) {
        print_json(0);
        return 0;
    }

    start += strlen(SESSION_COOKIE_NAME);

    // Copy SESSION_ID_LENGTH characters or until semicolon
    int i = 0;
    while (i < SESSION_ID_LENGTH && start[i] && start[i] != ';') {
        session_id[i] = start[i];
        i++;
    }
    session_id[i] = '\0';

    if (i != SESSION_ID_LENGTH) {
        print_json(0);
        return 0;
    }

    // Build session path and check
    char session_path[512];
    snprintf(session_path, sizeof(session_path), "%s%s", SESSION_DIR, session_id);

    if (access(session_path, F_OK) == 0) {
        print_json(1);
    } else {
        print_json(0);
    }

    return 0;
}
