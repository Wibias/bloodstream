#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <winhttp.h>
#include <bcrypt.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static wchar_t *utf8_to_wide(const uint8_t *src, size_t len) {
    if (!src && len > 0) return NULL;
    if (len == 0) {
        return (wchar_t *)calloc(1, sizeof(wchar_t));
    }
    int needed = MultiByteToWideChar(CP_UTF8, 0, (const char *)src, (int)len, NULL, 0);
    if (needed <= 0) return NULL;
    wchar_t *out = (wchar_t *)calloc((size_t)needed + 1, sizeof(wchar_t));
    if (!out) return NULL;
    if (MultiByteToWideChar(CP_UTF8, 0, (const char *)src, (int)len, out, needed) <= 0) {
        free(out);
        return NULL;
    }
    out[needed] = L'\0';
    return out;
}

// Persistent WinHTTP session for connection pooling & TLS session reuse.
static HINTERNET g_session = NULL;
static wchar_t *g_proxy = NULL;
static wchar_t *g_extra_headers = NULL;
static int g_timeout_ms = 20000;

static HINTERNET get_session(void) {
    if (!g_session) {
        DWORD access = g_proxy ? WINHTTP_ACCESS_TYPE_NAMED_PROXY : WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY;
        LPCWSTR proxy = g_proxy ? g_proxy : WINHTTP_NO_PROXY_NAME;
        g_session = WinHttpOpen(
            L"Mozilla/5.0 (Windows NT 10.0; Win64; x64) Bloodstream/0.1",
            access,
            proxy,
            WINHTTP_NO_PROXY_BYPASS,
            0
        );
        if (g_session) {
            int t = g_timeout_ms > 0 ? g_timeout_ms : 20000;
            WinHttpSetTimeouts(g_session, t, t, t, t);
#ifdef WINHTTP_OPTION_ENABLE_HTTP_PROTOCOL
            DWORD http_proto = WINHTTP_PROTOCOL_FLAG_HTTP2;
            WinHttpSetOption(g_session, WINHTTP_OPTION_ENABLE_HTTP_PROTOCOL, &http_proto, sizeof(http_proto));
#endif
        }
    }
    return g_session;
}

void bs_http_configure(
    const uint8_t *proxy, size_t proxy_len,
    const uint8_t *extra_headers, size_t extra_headers_len,
    uint32_t timeout_ms
) {
    if (g_session) {
        WinHttpCloseHandle(g_session);
        g_session = NULL;
    }
    free(g_proxy);
    g_proxy = (proxy && proxy_len > 0) ? utf8_to_wide(proxy, proxy_len) : NULL;
    free(g_extra_headers);
    g_extra_headers = (extra_headers && extra_headers_len > 0) ? utf8_to_wide(extra_headers, extra_headers_len) : NULL;
    if (timeout_ms > 0) {
        g_timeout_ms = (int)timeout_ms;
    }
}

int64_t bs_http_request(
    const uint8_t *method, size_t method_len,
    const uint8_t *url, size_t url_len,
    const uint8_t *headers, size_t headers_len,
    const uint8_t *body, size_t body_len,
    uint32_t *out_status,
    uint8_t *out_buf, size_t out_cap
) {
    if (!out_status) return -1;
    *out_status = 0;

    wchar_t *wmethod = utf8_to_wide(method, method_len);
    wchar_t *wurl = utf8_to_wide(url, url_len);
    wchar_t *wheaders = (headers_len > 0) ? utf8_to_wide(headers, headers_len) : NULL;
    if (!wmethod || !wurl) {
        free(wmethod);
        free(wurl);
        free(wheaders);
        return -(int64_t)ERROR_INVALID_PARAMETER;
    }

    URL_COMPONENTS uc;
    memset(&uc, 0, sizeof(uc));
    uc.dwStructSize = sizeof(uc);
    wchar_t host_buf[256];
    wchar_t path_buf[8192];
    uc.lpszHostName = host_buf;
    uc.dwHostNameLength = 256;
    uc.lpszUrlPath = path_buf;
    uc.dwUrlPathLength = 8192;

    if (!WinHttpCrackUrl(wurl, 0, 0, &uc)) {
        DWORD err = GetLastError();
        free(wmethod);
        free(wurl);
        free(wheaders);
        return -(int64_t)err;
    }
    free(wurl);

    HINTERNET hSession = get_session();
    if (!hSession) {
        DWORD err = GetLastError();
        free(wmethod);
        free(wheaders);
        return -(int64_t)err;
    }

    HINTERNET hConnect = NULL;
    HINTERNET hRequest = NULL;
    int64_t result = -1;

    hConnect = WinHttpConnect(hSession, host_buf, uc.nPort, 0);
    if (!hConnect) { result = -(int64_t)GetLastError(); goto cleanup; }

    DWORD flags = (uc.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0;
    hRequest = WinHttpOpenRequest(
        hConnect,
        wmethod,
        path_buf,
        NULL,
        WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES,
        flags
    );
    if (!hRequest) { result = -(int64_t)GetLastError(); goto cleanup; }

    DWORD redir = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
    WinHttpSetOption(hRequest, WINHTTP_OPTION_REDIRECT_POLICY, &redir, sizeof(redir));

    if (g_extra_headers) {
        WinHttpAddRequestHeaders(hRequest, g_extra_headers, (DWORD)-1L, WINHTTP_ADDREQ_FLAG_ADD);
    }

    LPCWSTR hdr_ptr = wheaders ? wheaders : WINHTTP_NO_ADDITIONAL_HEADERS;
    DWORD hdr_len = wheaders ? (DWORD)-1L : 0;
    LPVOID body_ptr = (body && body_len > 0) ? (LPVOID)body : WINHTTP_NO_REQUEST_DATA;
    DWORD body_sz = (DWORD)body_len;

    if (!WinHttpSendRequest(hRequest, hdr_ptr, hdr_len, body_ptr, body_sz, body_sz, 0)) {
        result = -(int64_t)GetLastError();
        goto cleanup;
    }
    if (!WinHttpReceiveResponse(hRequest, NULL)) {
        result = -(int64_t)GetLastError();
        goto cleanup;
    }

    DWORD status = 0;
    DWORD status_size = sizeof(status);
    if (!WinHttpQueryHeaders(
        hRequest,
        WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
        WINHTTP_HEADER_NAME_BY_INDEX,
        &status,
        &status_size,
        WINHTTP_NO_HEADER_INDEX
    )) {
        result = -(int64_t)GetLastError();
        goto cleanup;
    }
    *out_status = (uint32_t)status;

    size_t total = 0;
    for (;;) {
        DWORD avail = 0;
        if (!WinHttpQueryDataAvailable(hRequest, &avail)) {
            result = -(int64_t)GetLastError();
            goto cleanup;
        }
        if (avail == 0) break;
        size_t space = (total < out_cap) ? (out_cap - total) : 0;
        if (space == 0) break;
        DWORD to_read = (avail < (DWORD)space) ? avail : (DWORD)space;
        DWORD read_now = 0;
        if (!WinHttpReadData(hRequest, out_buf + total, to_read, &read_now)) {
            result = -(int64_t)GetLastError();
            goto cleanup;
        }
        if (read_now == 0) break;
        total += (size_t)read_now;
    }
    result = (int64_t)total;

cleanup:
    if (hRequest) WinHttpCloseHandle(hRequest);
    if (hConnect) WinHttpCloseHandle(hConnect);
    free(wmethod);
    free(wheaders);
    return result;
}

int32_t bs_stdout_write_bin(const uint8_t *data, size_t len) {
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    if (hOut == INVALID_HANDLE_VALUE || hOut == NULL) return 0;
    size_t written_total = 0;
    while (written_total < len) {
        DWORD chunk = (DWORD)((len - written_total) > 65536 ? 65536 : (len - written_total));
        DWORD written = 0;
        if (!WriteFile(hOut, data + written_total, chunk, &written, NULL) || written == 0) {
            return 0;
        }
        written_total += (size_t)written;
    }
    return 1;
}

int32_t bs_stderr_write(const uint8_t *data, size_t len) {
    HANDLE hErr = GetStdHandle(STD_ERROR_HANDLE);
    if (hErr == INVALID_HANDLE_VALUE || hErr == NULL) return 0;
    DWORD written = 0;
    return WriteFile(hErr, data, (DWORD)len, &written, NULL) ? 1 : 0;
}

void bs_sleep_ms(uint32_t ms) {
    Sleep((DWORD)ms);
}

int64_t bs_pipe_spawn(const uint8_t *cmd, size_t cmd_len) {
    wchar_t *wcmd = utf8_to_wide(cmd, cmd_len);
    if (!wcmd) return -1;

    SECURITY_ATTRIBUTES sa;
    memset(&sa, 0, sizeof(sa));
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;

    HANDLE hRead = NULL;
    HANDLE hWrite = NULL;
    if (!CreatePipe(&hRead, &hWrite, &sa, 2 * 1024 * 1024)) {
        free(wcmd);
        return -(int64_t)GetLastError();
    }
    SetHandleInformation(hWrite, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof(si));
    memset(&pi, 0, sizeof(pi));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = hRead;
    si.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
    si.hStdError = GetStdHandle(STD_ERROR_HANDLE);

    BOOL ok = CreateProcessW(
        NULL,
        wcmd,
        NULL,
        NULL,
        TRUE,
        0,
        NULL,
        NULL,
        &si,
        &pi
    );
    DWORD err = ok ? 0 : GetLastError();
    free(wcmd);
    CloseHandle(hRead);

    if (!ok) {
        CloseHandle(hWrite);
        return -(int64_t)err;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return (int64_t)(uintptr_t)hWrite;
}

int32_t bs_pipe_write(int64_t handle, const uint8_t *data, size_t len) {
    if (handle <= 0) return 0;
    HANDLE h = (HANDLE)(uintptr_t)handle;
    size_t written_total = 0;
    while (written_total < len) {
        DWORD chunk = (DWORD)((len - written_total) > 65536 ? 65536 : (len - written_total));
        DWORD written = 0;
        if (!WriteFile(h, data + written_total, chunk, &written, NULL) || written == 0) {
            return 0;
        }
        written_total += (size_t)written;
    }
    return 1;
}

void bs_pipe_close(int64_t handle) {
    if (handle > 0) {
        CloseHandle((HANDLE)(uintptr_t)handle);
    }
}

// --- Loopback HTTP server for Rillmux fast-start (--player-external-http) ---

static int g_wsa_init = 0;

static int ensure_wsa(void) {
    if (!g_wsa_init) {
        WSADATA wsa;
        if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
            return 0;
        }
        g_wsa_init = 1;
    }
    return 1;
}

int64_t bs_http_server_listen(const uint8_t *host, size_t host_len, uint32_t port) {
    if (!ensure_wsa()) return -1;
    char ip[64];
    if (host && host_len > 0 && host_len < sizeof(ip)) {
        memcpy(ip, host, host_len);
        ip[host_len] = '\0';
    } else {
        memcpy(ip, "127.0.0.1", 10);
    }

    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) return -(int64_t)WSAGetLastError();

    int yes = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, (const char *)&yes, sizeof(yes));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons((uint16_t)port);
    if (inet_pton(AF_INET, ip, &addr.sin_addr) != 1) {
        inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);
    }

    if (bind(s, (struct sockaddr *)&addr, sizeof(addr)) == SOCKET_ERROR) {
        int err = WSAGetLastError();
        closesocket(s);
        return -(int64_t)err;
    }
    if (listen(s, 4) == SOCKET_ERROR) {
        int err = WSAGetLastError();
        closesocket(s);
        return -(int64_t)err;
    }
    return (int64_t)(uintptr_t)s;
}

int64_t bs_http_server_accept_stream(int64_t listen_handle) {
    if (listen_handle <= 0) return -1;
    SOCKET ls = (SOCKET)(uintptr_t)listen_handle;
    SOCKET cs = accept(ls, NULL, NULL);
    closesocket(ls);
    if (cs == INVALID_SOCKET) return -(int64_t)WSAGetLastError();

    // Drain the incoming HTTP GET request headers
    char req_buf[4096];
    int total = 0;
    while (total < (int)sizeof(req_buf) - 1) {
        int n = recv(cs, req_buf + total, (int)sizeof(req_buf) - 1 - total, 0);
        if (n <= 0) break;
        total += n;
        req_buf[total] = '\0';
        if (strstr(req_buf, "\r\n\r\n") != NULL) break;
    }

    const char *hdr =
        "HTTP/1.1 200 OK\r\n"
        "Content-Type: video/mp2t\r\n"
        "Cache-Control: no-cache\r\n"
        "Connection: close\r\n\r\n";
    int hdr_len = (int)strlen(hdr);
    if (send(cs, hdr, hdr_len, 0) <= 0) {
        int err = WSAGetLastError();
        closesocket(cs);
        return -(int64_t)err;
    }
    return (int64_t)(uintptr_t)cs;
}

int32_t bs_http_server_send(int64_t client_handle, const uint8_t *data, size_t len) {
    if (client_handle <= 0) return 0;
    SOCKET cs = (SOCKET)(uintptr_t)client_handle;
    size_t sent_total = 0;
    while (sent_total < len) {
        int chunk = (int)((len - sent_total) > 65536 ? 65536 : (len - sent_total));
        int n = send(cs, (const char *)(data + sent_total), chunk, 0);
        if (n <= 0) return 0;
        sent_total += (size_t)n;
    }
    return 1;
}

void bs_http_server_close(int64_t handle) {
    if (handle > 0) {
        closesocket((SOCKET)(uintptr_t)handle);
    }
}

// sink_kind: 0 = stdout_bin, 1 = player stdin pipe, 2 = loopback HTTP socket, 3 = output file handle.
// record_handle: optional secondary file handle (>0) that receives a mirrored copy of every chunk.
// Returns: >0 bytes streamed, 0 on unexpected HTTP status (206 required for ranges, 200 otherwise),
// -1 on primary sink disconnected, -2 on pre-body network error, -3 on mid-body read error, -4 on recording write failure.

int64_t bs_http_stream_url(
    const uint8_t *url, size_t url_len,
    const uint8_t *range_hdr, size_t range_hdr_len,
    uint32_t sink_kind,
    int64_t sink_handle,
    int64_t record_handle
) {
    wchar_t *wurl = utf8_to_wide(url, url_len);
    if (!wurl) return -2;

    URL_COMPONENTS uc;
    memset(&uc, 0, sizeof(uc));
    uc.dwStructSize = sizeof(uc);
    wchar_t host_buf[256];
    wchar_t path_buf[8192];
    uc.lpszHostName = host_buf;
    uc.dwHostNameLength = 256;
    uc.lpszUrlPath = path_buf;
    uc.dwUrlPathLength = 8192;

    if (!WinHttpCrackUrl(wurl, 0, 0, &uc)) {
        free(wurl);
        return -2;
    }
    free(wurl);

    HINTERNET hSession = get_session();
    if (!hSession) return -2;

    HINTERNET hConnect = WinHttpConnect(hSession, host_buf, uc.nPort, 0);
    if (!hConnect) return -2;

    DWORD flags = (uc.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0;
    HINTERNET hRequest = WinHttpOpenRequest(
        hConnect, L"GET", path_buf, NULL, WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES, flags
    );
    if (!hRequest) {
        WinHttpCloseHandle(hConnect);
        return -2;
    }

    DWORD redir = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
    WinHttpSetOption(hRequest, WINHTTP_OPTION_REDIRECT_POLICY, &redir, sizeof(redir));
    if (g_extra_headers) {
        WinHttpAddRequestHeaders(hRequest, g_extra_headers, (DWORD)-1L, WINHTTP_ADDREQ_FLAG_ADD);
    }
    wchar_t *wrange = (range_hdr && range_hdr_len > 0) ? utf8_to_wide(range_hdr, range_hdr_len) : NULL;

    int64_t result = -2;
    LPCWSTR rh_ptr = wrange ? wrange : WINHTTP_NO_ADDITIONAL_HEADERS;
    DWORD rh_len = wrange ? (DWORD)-1L : 0;
    if (!WinHttpSendRequest(hRequest, rh_ptr, rh_len, WINHTTP_NO_REQUEST_DATA, 0, 0, 0)) {
        free(wrange);
        goto cleanup;
    }
    free(wrange);
    if (!WinHttpReceiveResponse(hRequest, NULL)) {
        goto cleanup;
    }

    DWORD status = 0;
    DWORD status_size = sizeof(status);
    if (!WinHttpQueryHeaders(
        hRequest,
        WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
        WINHTTP_HEADER_NAME_BY_INDEX,
        &status, &status_size, WINHTTP_NO_HEADER_INDEX
    )) {
        goto cleanup;
    }
    int has_range = (range_hdr && range_hdr_len > 0);
    if (has_range ? (status != 206) : (status != 200)) {
        result = 0;
        goto cleanup;
    }

    uint8_t chunk[32768];
    int64_t total = 0;
    for (;;) {
        DWORD read_now = 0;
        if (!WinHttpReadData(hRequest, chunk, sizeof(chunk), &read_now)) {
            result = (total > 0) ? -3 : -2;
            goto cleanup;
        }
        if (read_now == 0) break;
        int32_t ok = 0;
        if (sink_kind == 0) {
            ok = bs_stdout_write_bin(chunk, (size_t)read_now);
        } else if (sink_kind == 1 || sink_kind == 3) {
            ok = bs_pipe_write(sink_handle, chunk, (size_t)read_now);
        } else {
            ok = bs_http_server_send(sink_handle, chunk, (size_t)read_now);
        }
        if (!ok) {
            result = -1;
            goto cleanup;
        }
        if (record_handle > 0) {
            if (!bs_pipe_write(record_handle, chunk, (size_t)read_now)) {
                result = -4;
                goto cleanup;
            }
        }
        total += (int64_t)read_now;
    }
    result = total;

cleanup:
    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    return result;
}

#define BS_PREFETCH_SLOTS 4

typedef struct {
    char *url;
    size_t url_len;
    uint8_t *buf;
    size_t cap;
    int64_t bytes;
    uint32_t status;
    HANDLE thread;
} PrefetchJob;

static PrefetchJob g_prefetch_slots[BS_PREFETCH_SLOTS] = {0};

static DWORD WINAPI prefetch_worker(LPVOID arg) {
    PrefetchJob *job = (PrefetchJob *)arg;
    const uint8_t m[] = "GET";
    job->status = 0;
    job->bytes = bs_http_request(
        m, 3,
        (const uint8_t *)job->url, job->url_len,
        NULL, 0, NULL, 0,
        &job->status, job->buf, job->cap
    );
    return 0;
}

int32_t bs_prefetch_start_slot(uint32_t slot, const uint8_t *url, size_t url_len) {
    if (slot >= BS_PREFETCH_SLOTS) return 0;
    PrefetchJob *job = &g_prefetch_slots[slot];
    if (job->thread) {
        WaitForSingleObject(job->thread, INFINITE);
        CloseHandle(job->thread);
        job->thread = NULL;
    }
    if (!job->buf) {
        job->cap = 4 * 1024 * 1024;
        job->buf = (uint8_t *)malloc(job->cap);
        if (!job->buf) return 0;
    }
    free(job->url);
    job->url = (char *)malloc(url_len + 1);
    if (!job->url) return 0;
    memcpy(job->url, url, url_len);
    job->url[url_len] = '\0';
    job->url_len = url_len;
    job->bytes = -1;
    job->status = 0;
    job->thread = CreateThread(NULL, 0, prefetch_worker, job, 0, NULL);
    return job->thread ? 1 : 0;
}

int64_t bs_prefetch_flush_slot(uint32_t slot, uint32_t sink_kind, int64_t sink_handle, int64_t record_handle) {
    if (slot >= BS_PREFETCH_SLOTS) return -2;
    PrefetchJob *job = &g_prefetch_slots[slot];
    if (!job->thread) return -2;
    WaitForSingleObject(job->thread, INFINITE);
    CloseHandle(job->thread);
    job->thread = NULL;
    if (job->status != 200 || job->bytes <= 0) {
        return 0;
    }
    int32_t ok = 0;
    if (sink_kind == 0) {
        ok = bs_stdout_write_bin(job->buf, (size_t)job->bytes);
    } else if (sink_kind == 1 || sink_kind == 3) {
        ok = bs_pipe_write(sink_handle, job->buf, (size_t)job->bytes);
    } else {
        ok = bs_http_server_send(sink_handle, job->buf, (size_t)job->bytes);
    }
    if (!ok) {
        return -1;
    }
    if (record_handle > 0) {
        if (!bs_pipe_write(record_handle, job->buf, (size_t)job->bytes)) {
            return -4;
        }
    }
    return job->bytes;
}

int32_t bs_prefetch_start(const uint8_t *url, size_t url_len) {
    return bs_prefetch_start_slot(0, url, url_len);
}

int64_t bs_prefetch_flush(uint32_t sink_kind, int64_t sink_handle, int64_t record_handle) {
    return bs_prefetch_flush_slot(0, sink_kind, sink_handle, record_handle);
}

int64_t bs_aes128_cbc_decrypt(
    const uint8_t *key, size_t key_len,
    const uint8_t *iv, size_t iv_len,
    const uint8_t *ciphertext, size_t ct_len,
    uint8_t *out_buf, size_t out_cap
) {
    if (key_len != 16 || iv_len != 16 || ct_len == 0 || (ct_len % 16) != 0 || out_cap < ct_len) {
        return -1;
    }
    BCRYPT_ALG_HANDLE hAlg = NULL;
    BCRYPT_KEY_HANDLE hKey = NULL;
    int64_t result = -1;

    if (BCryptOpenAlgorithmProvider(&hAlg, BCRYPT_AES_ALGORITHM, NULL, 0) != 0) {
        goto cleanup;
    }
    if (BCryptSetProperty(
        hAlg, BCRYPT_CHAINING_MODE,
        (PUCHAR)BCRYPT_CHAIN_MODE_CBC, sizeof(BCRYPT_CHAIN_MODE_CBC), 0
    ) != 0) {
        goto cleanup;
    }
    if (BCryptGenerateSymmetricKey(hAlg, &hKey, NULL, 0, (PUCHAR)key, (ULONG)key_len, 0) != 0) {
        goto cleanup;
    }
    uint8_t iv_copy[16];
    memcpy(iv_copy, iv, 16);
    ULONG out_len = 0;
    if (BCryptDecrypt(
        hKey,
        (PUCHAR)ciphertext, (ULONG)ct_len,
        NULL,
        iv_copy, 16,
        out_buf, (ULONG)out_cap,
        &out_len,
        BCRYPT_BLOCK_PADDING
    ) != 0) {
        goto cleanup;
    }
    result = (int64_t)out_len;

cleanup:
    if (hKey) BCryptDestroyKey(hKey);
    if (hAlg) BCryptCloseAlgorithmProvider(hAlg, 0);
    return result;
}

int64_t bs_file_open_write(const uint8_t *path, size_t path_len, int32_t overwrite) {
    wchar_t *wpath = utf8_to_wide(path, path_len);
    if (!wpath) return -(int64_t)ERROR_INVALID_PARAMETER;
    DWORD disp = (overwrite != 0) ? CREATE_ALWAYS : CREATE_NEW;
    HANDLE h = CreateFileW(
        wpath,
        GENERIC_WRITE,
        FILE_SHARE_READ,
        NULL,
        disp,
        FILE_ATTRIBUTE_NORMAL,
        NULL
    );
    DWORD err = (h == INVALID_HANDLE_VALUE) ? GetLastError() : 0;
    free(wpath);
    if (h == INVALID_HANDLE_VALUE) {
        return -(int64_t)err;
    }
    return (int64_t)(uintptr_t)h;
}

int32_t bs_spawn_wait(const uint8_t *cmd, size_t cmd_len) {
    wchar_t *wcmd = utf8_to_wide(cmd, cmd_len);
    if (!wcmd) return -1;
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof(si));
    memset(&pi, 0, sizeof(pi));
    si.cb = sizeof(si);
    BOOL ok = CreateProcessW(NULL, wcmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi);
    DWORD err = ok ? 0 : GetLastError();
    free(wcmd);
    if (!ok) return -(int32_t)err;
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 0;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return (int32_t)code;
}

int64_t bs_http_server_accept_keep_listening(int64_t listen_handle) {
    if (listen_handle <= 0) return -1;
    SOCKET ls = (SOCKET)(uintptr_t)listen_handle;
    SOCKET cs = accept(ls, NULL, NULL);
    if (cs == INVALID_SOCKET) return -(int64_t)WSAGetLastError();

    char req_buf[4096];
    int total = 0;
    while (total < (int)sizeof(req_buf) - 1) {
        int n = recv(cs, req_buf + total, (int)sizeof(req_buf) - 1 - total, 0);
        if (n <= 0) break;
        total += n;
        req_buf[total] = '\0';
        if (strstr(req_buf, "\r\n\r\n") != NULL) break;
    }

    const char *hdr =
        "HTTP/1.1 200 OK\r\n"
        "Content-Type: video/mp2t\r\n"
        "Cache-Control: no-cache\r\n"
        "Connection: close\r\n\r\n";
    int hdr_len = (int)strlen(hdr);
    if (send(cs, hdr, hdr_len, 0) <= 0) {
        int err = WSAGetLastError();
        closesocket(cs);
        return -(int64_t)err;
    }
    return (int64_t)(uintptr_t)cs;
}
