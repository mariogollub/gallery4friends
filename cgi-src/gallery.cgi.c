#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <time.h>

#define SESSION_DIR "/var/www/html/photogallery/webroot/sessions"
#define POST_DIR "/var/www/html/photogallery/webroot/posts"
#define UPLOAD_DIR "/var/www/html/photogallery/webroot/uploads"
#define COMMENT_DIR "/var/www/html/photogallery/webroot/comments"

#define MAX_USERNAME 64
#define MAX_LINE 1024

void html_header(const char *username) {
    puts("Content-Type: text/html\n");
    puts("<!DOCTYPE html><html lang='en'><head><meta charset='UTF-8'>");
    puts("<meta name='viewport' content='width=device-width, initial-scale=1.0'>");
    puts("<title>Gallery</title>");
    puts("<style>");
    puts("body { margin: 0; font-family: sans-serif; background: #121212; color: #e0e0e0; }");
    puts(".menu { background: #1a1a1a; padding: 10px; position: sticky; top: 0; display: flex; justify-content: space-between; align-items: center; }");
    puts("form input, form button { background: #222; color: #eee; border: 1px solid #444; padding: 6px; margin-right: 8px; }");
    puts(".post { margin: 20px auto; max-width: 600px; background: #1f1f1f; padding: 10px; border-radius: 8px; }");
    puts(".timestamp { color: #888; font-size: 0.8em; }");
    puts("img, video { max-width: 100%; border-radius: 4px; display: block; margin: 10px 0; }");
    puts(".username { font-weight: bold; }");
    puts("</style></head><body>");

    printf("<div class='menu'>\n");
    printf("<form method='POST' action='/cgi-local/upload.cgi' enctype='multipart/form-data'>");
    printf("<input type='file' name='file' required>");
    printf("<input type='hidden' name='user' value='%s'>", username);
    printf("<button type='submit'>Upload</button>");
    printf("</form>");

    puts("<div style='position: absolute; top: 10px; right: 10px; display: flex; align-items: center; gap: 10px;'>");

    // Logged-in username text
    printf("<span style='color: white;'>Logged in as: <b>%s</b></span>", username);

    // Logout button
    puts("<form method='POST' action='/cgi-local/logout.cgi' style='margin: 0;'>");
    puts("  <button type='submit' style='background-color: #b00; color: white; border: none; padding: 8px 12px; border-radius: 6px; cursor: pointer;'>");
    puts("    Logout");
    puts("  </button>");
    puts("</form>");

    puts("</div>");

    puts("</div>");
}

void html_footer() {
    puts("</body></html>");
}

// Get username from session
int get_username_from_cookie(char *username, size_t maxlen) {
    char *cookie = getenv("HTTP_COOKIE");
    if (!cookie) return 0;

    char *session_start = strstr(cookie, "SESSION=");
    if (!session_start) return 0;

    char session_id[129] = {0};
    sscanf(session_start, "SESSION=%128[^;]", session_id);

    char path[512];
    snprintf(path, sizeof(path), "%s/%s", SESSION_DIR, session_id);

    FILE *f = fopen(path, "r");
    if (!f) return 0;

    fgets(username, maxlen, f);
    username[strcspn(username, "\n")] = 0;
    fclose(f);
    return 1;
}

// Parse post metadata (timestamp|username|filename)
void display_post(const char *postfile, const char *current_user) {
    char path[512];
    snprintf(path, sizeof(path), "%s/%s", POST_DIR, postfile);

    FILE *f = fopen(path, "r");
    if (!f) return;

    char line[MAX_LINE];
    if (!fgets(line, sizeof(line), f)) {
        fclose(f);
        return;
    }
    fclose(f);

    char timestamp[64], username[MAX_USERNAME], filename[256];
    sscanf(line, "%63[^|]|%63[^|]|%255[^\n]", timestamp, username, filename);

    printf("<div class='post'>\n");
    printf("<div class='timestamp'>Uploaded: %s</div>\n", timestamp);
    printf("<div class='username'>User: %s</div>\n", username);

    char file_ext[8] = "";
    const char *dot = strrchr(filename, '.');
    if (dot) strncpy(file_ext, dot + 1, sizeof(file_ext));

    if (strcasecmp(file_ext, "jpg")  == 0 ||
	strcasecmp(file_ext, "jpeg") == 0 ||
	strcasecmp(file_ext, "png")  == 0 ||
	strcasecmp(file_ext, "svg")  == 0 ||
	strcasecmp(file_ext, "png")  == 0 ||
	strcasecmp(file_ext, "png")  == 0) {
        printf("<img src='/uploads/%s'>\n", filename);
    } else if (strcasecmp(file_ext, "mp4") == 0 || strcasecmp(file_ext, "webm") == 0) {
        printf("<video controls src='/uploads/%s'></video>\n", filename);
    } else {
        printf("<p>[Unsupported file type]</p>");
    }

    // Delete button if uploader matches
    if (strcmp(username, current_user) == 0) {
        printf("<form method='POST' action='/cgi-local/delete.cgi'>");
        printf("<input type='hidden' name='file' value='%s'>", filename);
        printf("<input type='hidden' name='post' value='%s'>", postfile);
        printf("<button type='submit'>Delete File</button>");
        printf("</form>");
    }

    printf("</div>\n");
}



int post_sort(const void *a, const void *b) {
    return strcmp(*(const char **)b, *(const char **)a);  // newest first
}

void redirect_to_login() {
    puts("Status: 302 Found");
    puts("Location: /index.html");
    puts("Content-Type: text/html\n");
    puts("<html><body>Redirecting to login...</body></html>");
}


int main(void) {
    char username[MAX_USERNAME] = {0};
    if (!get_username_from_cookie(username, sizeof(username))) {
        //puts("Content-Type: text/html\n\n<h1>Unauthorized</h1><p>Login required.</p>");
	redirect_to_login();
        return 0;
    }

    html_header(username);

    // Load post list
    DIR *dir = opendir(POST_DIR);
    if (!dir) {
        puts("<p>Error: Could not open post directory.</p>");
        html_footer();
        return 0;
    }

    struct dirent *entry;
    char *posts[1024];
    int count = 0;

    while ((entry = readdir(dir)) && count < 1024) {
        if (strstr(entry->d_name, ".post")) {
            posts[count++] = strdup(entry->d_name);
        }
    }
    closedir(dir);

    qsort(posts, count, sizeof(char *), post_sort);

    for (int i = 0; i < count; ++i) {
        display_post(posts[i], username);
        free(posts[i]);
    }

    char *query = getenv("QUERY_STRING");
    int show_success = query && strstr(query, "success=1");

    if (show_success) {
        printf("<div id=\"uploadSuccess\" style=\"position:fixed; top:20px; left:50%%; transform:translateX(-50%%); background-color:#2e7d32; color:white; padding:10px 20px; border-radius:8px; z-index:1000;\">Upload successful!</div>\n");
        printf("<script>setTimeout(() => { const e = document.getElementById('uploadSuccess'); if (e) e.style.display = 'none'; }, 3000);</script>\n");
    }


    html_footer();
    return 0;
}
