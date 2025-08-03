#define _GNU_SOURCE

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <ctype.h>

#define SESSION_DIR "/var/www/html/photogallery/webroot/sessions"
#define UPLOAD_DIR "/var/www/html/photogallery/webroot/uploads"
#define POST_DIR    "/var/www/html/photogallery/webroot/posts"
#define MAX_BOUNDARY 128
#define MAX_FILENAME 256
#define MAX_USERNAME 64

void sanitize_filename(char *filename) {
    for (; *filename; filename++) {
        if (!isalnum(*filename) && *filename != '.' && *filename != '_' && *filename != '-')
            *filename = '_';
    }
}

char *get_cookie_username() {
    char *cookie = getenv("HTTP_COOKIE");
    if (!cookie) return NULL;

    static char session_id[65];
    char *id_start = strstr(cookie, "SESSION=");
    if (!id_start) return NULL;

    id_start += strlen("SESSION=");
    sscanf(id_start, "%64[^;]", session_id);

    char session_file[512];
    snprintf(session_file, sizeof(session_file), "%s/%s", SESSION_DIR, session_id);
    FILE *fp = fopen(session_file, "r");
    if (!fp) return NULL;

    static char username[MAX_USERNAME];
    if (!fgets(username, sizeof(username), fp)) {
        fclose(fp);
        return NULL;
    }
    fclose(fp);

    char *newline = strchr(username, '\n');
    if (newline) *newline = '\0';

    return username;
}

void fail(const char *msg) {
    printf("Content-Type: text/plain\r\n\r\nUpload failed: %s\n", msg);
    exit(1);
}

int main(void) {
    //printf("Content-Type: text/plain\r\n\r\n");

    char *content_type = getenv("CONTENT_TYPE");
    char *content_length_str = getenv("CONTENT_LENGTH");
    if (!content_type || !content_length_str)
        fail("Missing headers");

    long content_length = strtol(content_length_str, NULL, 10);
    if (content_length <= 0 || content_length > 1024 * 1024 * 1024)
        fail("Invalid content length");

    char boundary[MAX_BOUNDARY] = {0};
    char *bpos = strstr(content_type, "boundary=");
    if (!bpos || sscanf(bpos, "boundary=%127s", boundary) != 1)
        fail("No boundary found");

    char full_boundary[MAX_BOUNDARY + 3];
    snprintf(full_boundary, sizeof(full_boundary), "--%s", boundary);

    char *username = get_cookie_username();
    if (!username) fail("Unauthorized");

    char *data = malloc(content_length);
    if (!data) fail("Memory allocation failed");
    if (fread(data, 1, content_length, stdin) != content_length)
        fail("Failed to read POST data");

    char *part_start = strstr(data, full_boundary);
    if (!part_start) fail("Boundary not found");
    part_start += strlen(full_boundary);

    while (part_start < data + content_length) {
        if (strncmp(part_start, "\r\n", 2) == 0) part_start += 2;
        else break;
    }

    char *headers_end = strstr(part_start, "\r\n\r\n");
    if (!headers_end) fail("Invalid headers");

    char *disposition = strstr(part_start, "Content-Disposition:");
    if (!disposition || !strstr(disposition, "filename="))
        fail("Missing filename");

    char filename[MAX_FILENAME] = "upload.bin";
    char *fn = strstr(disposition, "filename=");
    if (fn) {
        fn += 9;
        if (*fn == '"') fn++;
        sscanf(fn, "%255[^\"]", filename);
        sanitize_filename(filename);
    }

    char *file_data = headers_end + 4;
    char *search_start = file_data;

    // Find next boundary
    char boundary_delim[MAX_BOUNDARY + 5];
    snprintf(boundary_delim, sizeof(boundary_delim), "\r\n--%s", boundary);

    char *file_end = memmem(search_start, data + content_length - search_start, boundary_delim, strlen(boundary_delim));
    if (!file_end) fail("Couldn't find file end");

    size_t file_size = file_end - file_data;
    if (file_size <= 0) fail("Empty upload");

    char filepath[512];
    snprintf(filepath, sizeof(filepath), "%s/%s", UPLOAD_DIR, filename);
    FILE *out = fopen(filepath, "wb");
    if (!out) fail("Failed to write file");
    fwrite(file_data, 1, file_size, out);
    fclose(out);

    // Save metadata
    time_t now = time(NULL);
    struct tm *tm = localtime(&now);
    char timestamp[64];
    strftime(timestamp, sizeof(timestamp), "%Y-%m-%d %H:%M:%S", tm);

    char postfile[512];
    snprintf(postfile, sizeof(postfile), "%s/%ld_%s.post", POST_DIR, now, filename);
    FILE *pf = fopen(postfile, "w");
    if (pf) {
        fprintf(pf, "%s|%s|%s\n", timestamp, username, filename);
        fclose(pf);
    }

    free(data);
    //printf("Upload successful\n");
    //printf("<meta http-equiv=\"refresh\" content=\"1;url=/cgi-local/gallery.cgi\">\n");
    printf("Status: 303 See Other\r\n");
    printf("Location: /cgi-local/gallery.cgi?success=1\r\n\r\n");

    return 0;
}
