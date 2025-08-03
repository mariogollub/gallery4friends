#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>

#define SESSION_DIR "/var/www/html/photogallery/webroot/sessions/"
#define UPLOAD_DIR  "/var/www/html/photogallery/webroot/uploads/"
#define POST_DIR    "/var/www/html/photogallery/webroot/posts/"
#define COMMENT_DIR "/var/www/html/photogallery/webroot/comments/"

void decode_url(char *src) {
    char *dst = src;
    while (*src) {
        if (*src == '+') {
            *dst++ = ' ';
            src++;
        } else if (*src == '%' && src[1] && src[2]) {
            char hex[3] = { src[1], src[2], 0 };
            *dst++ = strtol(hex, NULL, 16);
            src += 3;
        } else {
            *dst++ = *src++;
        }
    }
    *dst = '\0';
}

int has_comments(const char *post_filename) {
    char comment_file[512];
    snprintf(comment_file, sizeof(comment_file), "%s%s.comments", COMMENT_DIR, post_filename);
    struct stat st;
    return stat(comment_file, &st) == 0;
}

char *get_cookie_username() {
    char *cookie = getenv("HTTP_COOKIE");
    if (!cookie) return NULL;

    char *session_key = strstr(cookie, "SESSION=");
    if (!session_key) return NULL;

    session_key += strlen("SESSION=");
    char *end = strchr(session_key, ';');
    if (end) *end = '\0';

    static char session_path[256];
    snprintf(session_path, sizeof(session_path), "%s%s", SESSION_DIR, session_key);

    FILE *f = fopen(session_path, "r");
    if (!f) return NULL;

    static char username[64];
    if (!fgets(username, sizeof(username), f)) {
        fclose(f);
        return NULL;
    }
    fclose(f);

    // Trim newline
    char *nl = strchr(username, '\n');
    if (nl) *nl = '\0';

    return username;
}

int main(void) {
    //printf("Content-Type: text/html\n\n");

    char *lenstr = getenv("CONTENT_LENGTH");
    if (!lenstr) {
        //printf("<p>Missing content length.</p>");
        return 1;
    }

    int len = atoi(lenstr);
    if (len <= 0 || len > 4096) {
        //printf("<p>Invalid content length.</p>");
        return 1;
    }

    char postdata[4096] = {0};
    fread(postdata, 1, len, stdin);

    char *file = strstr(postdata, "file=");
    char *post = strstr(postdata, "post=");
    if (!file || !post) {
        //printf("<p>Invalid form data.</p>");
        return 1;
    }

    file += 5;
    post += 5;

    char *file_end = strchr(file, '&');
    if (file_end) *file_end = '\0';

    decode_url(file);
    decode_url(post);

    // Get logged-in user from cookie/session
    char *current_user = get_cookie_username();
    if (!current_user) {
        //printf("<p>Unauthorized: You are not logged in.</p>");
        return 1;
    }

    // Open post to check uploader
    char post_path[512];
    snprintf(post_path, sizeof(post_path), "%s%s", POST_DIR, post);

    FILE *pf = fopen(post_path, "r");
    if (!pf) {
        //printf("<p>Post not found.</p>");
        return 1;
    }

    char line[512];
    if (!fgets(line, sizeof(line), pf)) {
        fclose(pf);
        //printf("<p>Post unreadable.</p>");
        return 1;
    }
    fclose(pf);

    char *pipe1 = strchr(line, '|');
    if (!pipe1) {
        //printf("<p>Malformed post.</p>");
        return 1;
    }

    char *pipe2 = strchr(pipe1 + 1, '|');
    if (!pipe2) {
        //printf("<p>Malformed post.</p>");
        return 1;
    }

    *pipe2 = '\0';
    char *uploader = pipe1 + 1;

    if (strcmp(current_user, uploader) != 0) {
        //printf("<p>Access denied. You are not the owner.</p>");
        return 1;
    }

    // Construct file path
    char filepath[512];
    snprintf(filepath, sizeof(filepath), "%s%s", UPLOAD_DIR, file);

    // Delete file if exists
    struct stat st;
    if (stat(filepath, &st) == 0) {
        unlink(filepath);
    }

    // Check for comments
    int comments_exist = has_comments(post);

    if (comments_exist) {
        // Keep post, mark file as deleted
        FILE *pfw = fopen(post_path, "a");
        if (pfw) {
            fprintf(pfw, "FILE_DELETED\n");
            fclose(pfw);
        }
        //printf("<p>File deleted. Post and comments preserved.</p>");
    } else {
        // No comments → delete post entirely
        unlink(post_path);
        //printf("<p>File and post deleted.</p>");
    }

    //printf("<meta http-equiv='refresh' content='1;url=/cgi-local/gallery.cgi'>");
    printf("Status: 303 See Other\r\n");
    printf("Location: /cgi-local/gallery.cgi\r\n");
    printf("Content-Type: text/plain\r\n\r\n");

    return 0;
}
