// INFO(mario): libssl-dev must be installed!!!
// $ cc -o login.cgi login.cgi.c -lssl -lcrypto


#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <openssl/sha.h>
#include <ctype.h>

#define MAX_INPUT 256
#define USER_DIR "/var/www/html/photogallery/webroot/users"
#define SESSION_DIR "/var/www/html/photogallery/webroot/sessions"
#define SESSION_COOKIE_NAME "SESSION"

// Escape user input for file/HTML safety
void sanitize(char *s) {
    while (*s) {
        if (!isalnum(*s) && *s != '-' && *s != '_') *s = '_';
        ++s;
    }
}

void hash_sha256(const char *input, char *output_hex) {
    unsigned char hash[SHA256_DIGEST_LENGTH];
    SHA256((const unsigned char *)input, strlen(input), hash);
    for (int i = 0; i < SHA256_DIGEST_LENGTH; i++)
        sprintf(output_hex + (i * 2), "%02x", hash[i]);
    output_hex[64] = 0;
}

void redirect_to_gallery() {
    puts("Status: 303 See Other");
    puts("Location: /cgi-local/gallery.cgi");
    puts("");
}

int main() {
    char *content_length_str = getenv("CONTENT_LENGTH");
    int content_length = content_length_str ? atoi(content_length_str) : 0;

    if (content_length <= 0 || content_length > 1000) {
        puts("Content-Type: text/plain\n\nBad request");
        return 1;
    }

    char post_data[1024] = {0};
    fread(post_data, 1, content_length, stdin);

    char username[MAX_INPUT] = {0}, password[MAX_INPUT] = {0};

    // Very simple parser (no URL decode)
    sscanf(post_data, "username=%255[^&]&password=%255s", username, password);

    sanitize(username);

    // Load stored hash from file
    char path[512];
    snprintf(path, sizeof(path), "%s/%s.txt", USER_DIR, username);

    FILE *f = fopen(path, "r");
    if (!f) {
        puts("Content-Type: text/html\n\n<h1>Login failed</h1><p>User not found.</p>");
        return 1;
    }

    char stored_hash[65];
    if (!fgets(stored_hash, sizeof(stored_hash), f)) {
        fclose(f);
        puts("Content-Type: text/plain\n\nServer error reading hash.");
        return 1;
    }
    fclose(f);

    char input_hash[65];
    hash_sha256(password, input_hash);

    if (strcmp(stored_hash, input_hash) != 0) {
        puts("Content-Type: text/html\n\n<h1>Login failed</h1><p>Incorrect password.</p>");
        return 1;
    }

    // Create session file
    srand(time(NULL) ^ getpid());
    char session_id[65];
    for (int i = 0; i < 64; ++i) {
        const char charset[] = "abcdefghijklmnopqrstuvwxyz0123456789";
        session_id[i] = charset[rand() % (sizeof(charset) - 1)];
    }
    session_id[64] = '\0';

    char session_path[512];
    snprintf(session_path, sizeof(session_path), "%s/%s", SESSION_DIR, session_id);
    FILE *s = fopen(session_path, "w");
    if (!s) {
        puts("Content-Type: text/plain\n\nFailed to create session.");
        return 1;
    }
    fprintf(s, "%s\n", username);
    fclose(s);

    // Output cookie and redirect
    printf("Set-Cookie: %s=%s; Path=/; HttpOnly\n", SESSION_COOKIE_NAME, session_id);
    redirect_to_gallery();

    return 0;
}
