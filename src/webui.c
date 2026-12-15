#define _POSIX_C_SOURCE 200809L
/* Localhost web frontend for the C Minor compiler. No framework or shell needed. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdarg.h>
#include <stdint.h>
#include <unistd.h>
#include <errno.h>
#include <signal.h>
#include <fcntl.h>
#include <time.h>
#include <poll.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <netinet/in.h>
#include <sys/time.h>
#include <arpa/inet.h>

#define DEFAULT_PORT 8787
#define MAX_SOURCE_BYTES 131072
#define MAX_HEADER_BYTES 16384
#define MAX_OUTPUT_BYTES 524288
#define PROCESS_TIMEOUT_MS 8000
#define READ_CHUNK 4096

typedef struct {
    char *data;
    size_t len, cap;
    int truncated;
} Buffer;

static void buffer_init(Buffer *b, size_t cap) {
    b->data = malloc(cap);
    if (!b->data) { perror("malloc"); exit(1); }
    b->len = 0;
    b->cap = cap;
    b->data[0] = '\0';
    b->truncated = 0;
}
static void buffer_add(Buffer *b, const char *data, size_t len) {
    if (len > b->cap - b->len - 1) { len = b->cap - b->len - 1; b->truncated = 1; }
    if (len) { memcpy(b->data + b->len, data, len); b->len += len; }
    b->data[b->len] = '\0';
}
static void buffer_free(Buffer *b) { free(b->data); b->data = NULL; }
static long long ticks_ms(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0;
    return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}
static void send_bytes(int fd, const char *data, size_t len) {
    while (len) {
        ssize_t n = send(fd, data, len, 0);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return;
        data += n; len -= (size_t)n;
    }
}
static void response(int fd, int status, const char *type, const char *body, size_t len) {
    const char *label = status == 200 ? "OK" : status == 204 ? "No Content"
        : status == 400 ? "Bad Request" : status == 403 ? "Forbidden"
        : status == 404 ? "Not Found" : status == 405 ? "Method Not Allowed"
        : status == 413 ? "Payload Too Large" : status == 500 ? "Internal Server Error"
        : status == 503 ? "Service Unavailable" : "Error";
    char header[512];
    int n = snprintf(header, sizeof(header),
        "HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\n"
        "Connection: close\r\nCache-Control: no-store\r\n"
        "X-Content-Type-Options: nosniff\r\nX-Frame-Options: DENY\r\n"
        "Content-Security-Policy: default-src 'self'; style-src 'self' https://fonts.googleapis.com; font-src 'self' https://fonts.gstatic.com; connect-src 'self'; img-src 'self' data:; script-src 'self'; base-uri 'none'; form-action 'none'\r\n\r\n",
        status, label, type, len);
    if (n > 0 && (size_t)n < sizeof(header)) send_bytes(fd, header, (size_t)n);
    else {
        const char *short_header = "HTTP/1.1 500 Internal Server Error\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
        send_bytes(fd, short_header, strlen(short_header)); return;
    }
    if (len && body) send_bytes(fd, body, len);
}
static void json_error(int fd, int status, const char *message) {
    const char *msg = message;
    /* Fixed messages here contain no JSON metacharacters. */
    char text[384];
    int n = snprintf(text, sizeof(text), "{\"ok\":false,\"error\":\"%s\",\"output\":\"%s\",\"exit_code\":1,\"elapsed_ms\":0}", msg, msg);
    if (n > 0 && (size_t)n < sizeof(text)) response(fd, status, "application/json; charset=utf-8", text, (size_t)n);
}
static void serve_file(int fd, const char *filename, const char *type) {
    FILE *file = fopen(filename, "rb");
    if (!file) { json_error(fd, 404, "File not found"); return; }
    if (fseek(file, 0, SEEK_END) != 0) { fclose(file); json_error(fd, 500, "Cannot read asset"); return; }
    long length = ftell(file);
    if (length < 0 || length > 1000000) { fclose(file); json_error(fd, 500, "Asset too large"); return; }
    rewind(file);
    char *contents = malloc((size_t)length + 1);
    if (!contents) { fclose(file); json_error(fd, 500, "Memory allocation failed"); return; }
    size_t n = fread(contents, 1, (size_t)length, file);
    fclose(file);
    if (n != (size_t)length) { free(contents); json_error(fd, 500, "Cannot read asset"); return; }
    response(fd, 200, type, contents, n);
    free(contents);
}
static void emit_quoted_json(Buffer *b, const char *s) {
    buffer_add(b, "\"", 1);
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
        char escape[7];
        if (*p == '"' || *p == '\\') { escape[0] = '\\'; escape[1] = (char)*p; buffer_add(b, escape, 2); }
        else if (*p == '\n') buffer_add(b, "\\n", 2);
        else if (*p == '\r') buffer_add(b, "\\r", 2);
        else if (*p == '\t') buffer_add(b, "\\t", 2);
        else if (*p < 32) { snprintf(escape, sizeof(escape), "\\u%04x", *p); buffer_add(b, escape, 6); }
        else buffer_add(b, (const char *)p, 1);
    }
    buffer_add(b, "\"", 1);
}
static int exists_in_path(const char *name) {
    const char *env = getenv("PATH");
    if (!env) return 0;
    char *copy = strdup(env);
    if (!copy) return 0;
    char *save = NULL;
    for (char *dir = strtok_r(copy, ":", &save); dir; dir = strtok_r(NULL, ":", &save)) {
        char namebuf[4096];
        if (snprintf(namebuf, sizeof(namebuf), "%s/%s", dir, name) < (int)sizeof(namebuf) && access(namebuf, X_OK) == 0) {
            free(copy); return 1;
        }
    }
    free(copy); return 0;
}
static int save_text(const char *path, const char *source, size_t bytes) {
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    size_t written = fwrite(source, 1, bytes, f);
    int closed = fclose(f);
    return written == bytes && closed == 0 ? 0 : -1;
}
static void read_result_file(Buffer *output, const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return;
    output->len = 0; output->data[0] = '\0'; output->truncated = 0;
    char data[READ_CHUNK];
    size_t n;
    while ((n = fread(data, 1, sizeof(data), f)) != 0) {
        if (output->len + n >= output->cap) { buffer_add(output, data, n); output->truncated = 1; break; }
        buffer_add(output, data, n);
    }
    fclose(f);
}
/* Replace ephemeral /tmp paths with the editor filename in visible diagnostics. */
static void normalize_source_paths(Buffer *output, const char *source_path) {
    size_t source_len = strlen(source_path);
    if (!source_len || !strstr(output->data, source_path)) return;
    Buffer normalized;
    buffer_init(&normalized, output->cap);
    const char *cursor = output->data;
    const char *next;
    while ((next = strstr(cursor, source_path)) != NULL) {
        buffer_add(&normalized, cursor, (size_t)(next - cursor));
        buffer_add(&normalized, "main.cm", 7);
        cursor = next + source_len;
    }
    buffer_add(&normalized, cursor, strlen(cursor));
    normalized.truncated |= output->truncated;
    buffer_free(output);
    *output = normalized;
}
static int run_compiler(char *const argv[], Buffer *output, long long *elapsed) {
    int pipes[2];
    if (pipe(pipes) != 0) return -1;
    long long begin = ticks_ms();
    pid_t child = fork();
    if (child < 0) { close(pipes[0]); close(pipes[1]); return -1; }
    if (child == 0) {
        setpgid(0, 0);
        close(pipes[0]);
        dup2(pipes[1], STDOUT_FILENO);
        dup2(pipes[1], STDERR_FILENO);
        close(pipes[1]);
        execv("./cminorcc", argv);
        perror("Unable to launch ./cminorcc. Build the compiler first with make");
        _exit(127);
    }
    close(pipes[1]);
    int flags = fcntl(pipes[0], F_GETFL, 0);
    if (flags != -1) fcntl(pipes[0], F_SETFL, flags | O_NONBLOCK);
    int status = 0, exited = 0, eof = 0, timed_out = 0;
    while (!eof || !exited) {
        char data[READ_CHUNK];
        struct pollfd pfd = {pipes[0], POLLIN | POLLHUP, 0};
        poll(&pfd, 1, 30);
        for (;;) {
            ssize_t count = read(pipes[0], data, sizeof(data));
            if (count > 0) { buffer_add(output, data, (size_t)count); continue; }
            if (count == 0) eof = 1;
            break;
        }
        if (!exited) {
            pid_t found = waitpid(child, &status, WNOHANG);
            if (found == child) exited = 1;
            else if (found < 0 && errno != EINTR) { exited = 1; status = 1; }
        }
        if (ticks_ms() - begin > PROCESS_TIMEOUT_MS) {
            if (!exited) { kill(-child, SIGKILL); kill(child, SIGKILL); waitpid(child, &status, 0); exited = 1; }
            timed_out = 1;
            break;
        }
    }
    close(pipes[0]);
    *elapsed = ticks_ms() - begin;
    if (timed_out) { const char *message = "\nCompiler timed out after 8 seconds.\n"; buffer_add(output, message, strlen(message)); return 124; }
    return WIFEXITED(status) ? WEXITSTATUS(status) : 1;
}
static int stage_valid(const char *stage) {
    const char *all[] = {"check", "tokens", "ast", "symbols", "ir", "llvm", "assembly"};
    for (size_t i = 0; i < sizeof(all)/sizeof(all[0]); i++) if (strcmp(stage, all[i]) == 0) return 1;
    return 0;
}
static void serve_compilation(int fd, const char *stage, const char *source, size_t source_len) {
    if (!stage_valid(stage)) { json_error(fd, 400, "Unknown compiler stage"); return; }
    if (source_len > MAX_SOURCE_BYTES) { json_error(fd, 413, "Source file exceeds web editor limit"); return; }
    if (memchr(source, 0, source_len)) { json_error(fd, 400, "Source contains an invalid NUL byte"); return; }
    if (access("./cminorcc", X_OK) != 0) { json_error(fd, 503, "Compiler not built. Run make first"); return; }
    char tempdir[] = "/tmp/cminor-web-XXXXXX";
    if (!mkdtemp(tempdir)) { json_error(fd, 500, "Cannot create temporary directory"); return; }
    char srcpath[256], outpath[256];
    snprintf(srcpath, sizeof(srcpath), "%s/source.cm", tempdir);
    snprintf(outpath, sizeof(outpath), "%s/output.%s", tempdir, strcmp(stage,"assembly") == 0 ? "s" : "ll");
    if (save_text(srcpath, source, source_len) != 0) {
        unlink(srcpath); rmdir(tempdir);
        json_error(fd, 500, "Cannot save temporary source"); return;
    }
    const char *mode = NULL;
    if (!strcmp(stage, "check")) mode = "--check";
    else if (!strcmp(stage, "tokens")) mode = "--dump-tokens";
    else if (!strcmp(stage, "ast")) mode = "--dump-ast";
    else if (!strcmp(stage, "symbols")) mode = "--dump-symbols";
    else if (!strcmp(stage, "ir")) mode = "--dump-ir";
    else if (!strcmp(stage, "llvm")) mode = "--emit-backend-ir";
    char *args[8] = {"./cminorcc", NULL, NULL, NULL, NULL, NULL, NULL, NULL};
    if (mode) {
        args[1] = (char *)mode;
        args[2] = srcpath;
        if (!strcmp(stage,"llvm")) { args[3] = "-o"; args[4] = outpath; }
    } else { args[1] = srcpath; args[2] = "-o"; args[3] = outpath; }
    Buffer output;
    buffer_init(&output, MAX_OUTPUT_BYTES + 1);
    long long elapsed = 0;
    int exitcode = run_compiler(args, &output, &elapsed);
    int ok = exitcode == 0;
    if (ok && (!strcmp(stage,"llvm") || !strcmp(stage,"assembly"))) read_result_file(&output, outpath);
    normalize_source_paths(&output, srcpath);
    if (ok && output.len == 0) { const char *success = "Compilation completed successfully."; buffer_add(&output, success, strlen(success)); }
    Buffer json;
    buffer_init(&json, MAX_OUTPUT_BYTES * 6 + 4096);
    char meta[128];
    int n = snprintf(meta, sizeof(meta), "{\"ok\":%s,\"exit_code\":%d,\"elapsed_ms\":%lld,\"truncated\":%s,\"output\":",
        ok ? "true" : "false", exitcode, elapsed, output.truncated ? "true" : "false");
    buffer_add(&json, meta, (size_t)n);
    emit_quoted_json(&json, output.data);
    buffer_add(&json, "}", 1);
    response(fd, 200, "application/json; charset=utf-8", json.data, json.len);
    buffer_free(&json);
    buffer_free(&output);
    unlink(srcpath); unlink(outpath); rmdir(tempdir);
}
static void serve_example(int fd, const char *name) {
    const char *examples[] = {"B1_precedence.cm", "B2_recursion.cm", "B3_loops.cm", "B4_void_calls.cm"};
    int allowed = 0;
    for (size_t i = 0; i < sizeof(examples)/sizeof(examples[0]); i++) if (!strcmp(name, examples[i])) allowed = 1;
    if (!allowed) { json_error(fd, 400, "Unknown example"); return; }
    char path[256];
    snprintf(path, sizeof(path), "examples/%s", name);
    serve_file(fd, path, "text/plain; charset=utf-8");
}
static void handle_client(int fd, int port) {
    struct timeval timeout = {5, 0};
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    char *request = malloc(MAX_SOURCE_BYTES + MAX_HEADER_BYTES + 2);
    if (!request) { json_error(fd, 500, "Memory allocation failed"); return; }
    size_t used = 0, header_end = 0;
    while (!header_end && used < MAX_HEADER_BYTES) {
        ssize_t n = recv(fd, request + used, MAX_HEADER_BYTES - used, 0);
        if (n <= 0) break;
        used += (size_t)n;
        request[used] = '\0';
        char *end = strstr(request, "\r\n\r\n");
        if (end) header_end = (size_t)(end - request) + 4;
    }
    if (!header_end) { free(request); json_error(fd, 400, "Malformed HTTP request"); return; }
    char method[16], target[256], version[24];
    if (sscanf(request, "%15s %255s %23s", method, target, version) != 3) {
        free(request); json_error(fd, 400, "Malformed request line"); return;
    }
    size_t body_received = used - header_end;
    char *headers = strstr(request, "\r\n");
    if (!headers) { free(request); json_error(fd, 400, "Missing headers"); return; }
    headers += 2;
    long long body_len = -1;
    int bad_origin = 0;
    char expected[64], expected_localhost[64];
    snprintf(expected, sizeof(expected), "http://127.0.0.1:%d", port);
    snprintf(expected_localhost, sizeof(expected_localhost), "http://localhost:%d", port);
    while (headers < request + header_end - 2) {
        char *next = strstr(headers, "\r\n");
        if (!next || next == headers) break;
        char saved = *next; *next = '\0';
        if (!strncasecmp(headers, "Content-Length:", 15)) {
            const char *value = headers + 15;
            while (*value == ' ' || *value == '\t') value++;
            char *endptr;
            unsigned long long parsed = strtoull(value, &endptr, 10);
            if (*value == '\0' || (*endptr && *endptr != ' ') || parsed > MAX_SOURCE_BYTES) body_len = -2;
            else body_len = (long long)parsed;
        }
        if (!strncasecmp(headers, "Origin:", 7)) {
            const char *origin = headers + 7;
            while (*origin == ' ' || *origin == '\t') origin++;
            if (strcmp(origin, expected) && strcmp(origin, expected_localhost)) bad_origin = 1;
        }
        *next = saved;
        headers = next + 2;
    }
    if (bad_origin) { free(request); json_error(fd, 403, "Cross-origin requests are blocked"); return; }
    if (!strcmp(method, "GET")) {
        if (!strcmp(target, "/") || !strcmp(target, "/index.html")) serve_file(fd, "web/index.html", "text/html; charset=utf-8");
        else if (!strcmp(target, "/styles.css")) serve_file(fd, "web/styles.css", "text/css; charset=utf-8");
        else if (!strcmp(target, "/app.js")) serve_file(fd, "web/app.js", "application/javascript; charset=utf-8");
        else if (!strcmp(target, "/favicon.ico")) response(fd, 204, "image/x-icon", "", 0);
        else if (!strcmp(target, "/api/health")) {
            char data[160];
            int n = snprintf(data, sizeof(data), "{\"ok\":true,\"compiler_available\":%s,\"backend_available\":%s,\"version\":\"1.0-C\"}",
                access("./cminorcc", X_OK) == 0 ? "true" : "false", exists_in_path("llc") ? "true" : "false");
            response(fd, 200, "application/json; charset=utf-8", data, (size_t)n);
        }
        else if (!strncmp(target, "/api/example?name=", 18)) serve_example(fd, target + 18);
        else json_error(fd, 404, "Route not found");
    } else if (!strcmp(method, "POST") && !strncmp(target, "/api/compile?stage=", 19)) {
        if (body_len == -2) json_error(fd, 413, "Source exceeds 128 KiB limit");
        else if (body_len < 0) json_error(fd, 400, "Content-Length header required");
        else {
            size_t len = (size_t)body_len;
            /* The first recv may already have consumed some/all of the body. */
            memmove(request, request + header_end, body_received);
            used = body_received;
            while (used < len) {
                ssize_t n = recv(fd, request + used, len - used, 0);
                if (n <= 0) break;
                used += (size_t)n;
            }
            if (used != len) json_error(fd, 400, "Incomplete request body");
            else { request[len] = '\0'; serve_compilation(fd, target + 19, request, len); }
        }
    } else if (!strcmp(method, "POST") || !strcmp(method, "GET")) json_error(fd, 404, "Route not found");
    else json_error(fd, 405, "Method not allowed");
    free(request);
}
int main(int argc, char **argv) {
    int port = DEFAULT_PORT;
    if (argc == 2 && !strcmp(argv[1], "--help")) {
        puts("C Minor Studio — local web UI for the C11 compiler\n"
             "Usage: ./webui [--port 8787]\n"
             "Starts a localhost-only web server. Open http://127.0.0.1:8787\n"
             "Requires ./cminorcc built with make. Stop with Ctrl+C.");
        return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "--port")) {
        char *end;
        long value = strtol(argv[2], &end, 10);
        if (*end || value < 1024 || value > 65535) { fprintf(stderr, "Port must be 1024..65535\n"); return 2; }
        port = (int)value;
    } else if (argc > 1) { fprintf(stderr, "Usage: ./webui [--port 8787]\n"); return 2; }
    signal(SIGPIPE, SIG_IGN);
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) { perror("socket"); return 1; }
    int yes = 1;
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons((uint16_t)port);
    if (bind(sock, (struct sockaddr *)&addr, sizeof(addr)) != 0) { perror("bind"); close(sock); return 1; }
    if (listen(sock, 16) != 0) { perror("listen"); close(sock); return 1; }
    printf("\n  C Minor Studio · Web Interface\n  ─────────────────────────────────────\n  Open: http://127.0.0.1:%d\n  Backend: %s\n  Stop: Ctrl+C\n\n", port,
        exists_in_path("llc") ? "LLVM llc available" : "LLVM llc unavailable (stage checks still work)");
    fflush(stdout);
    for (;;) {
        int client = accept(sock, NULL, NULL);
        if (client < 0) { if (errno == EINTR) continue; perror("accept"); break; }
        handle_client(client, port);
        close(client);
    }
    close(sock);
    return 0;
}
