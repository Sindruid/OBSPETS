#include "net.hpp"
#include "util.hpp"

#include <plugin-support.h>

#include <curl/curl.h>
#include <curl/websockets.h>

#include <winsock2.h>

#include <util/platform.h>

#include <algorithm>
#include <cstdio>

namespace obspet {

// who's asking, for the servers' logs (PLUGIN_VERSION is only known at run time)
static const char *user_agent()
{
	static const std::string ua = std::string("OBSPETS/") + PLUGIN_VERSION + " (+https://sindruid.com/streamtools)";
	return ua.c_str();
}

static std::atomic<bool> g_abort{false};

void net_init()
{
	g_abort = false;
	curl_global_init(CURL_GLOBAL_DEFAULT);
}

void net_abort()
{
	g_abort = true;
}

// curl calls this often while it works (also while it connects): nonzero ends the transfer
static int on_progress(void *, curl_off_t, curl_off_t, curl_off_t, curl_off_t)
{
	return g_abort ? 1 : 0;
}

static void abortable(CURL *c)
{
	curl_easy_setopt(c, CURLOPT_NOPROGRESS, 0L);
	curl_easy_setopt(c, CURLOPT_XFERINFOFUNCTION, on_progress);
}

void net_shutdown()
{
	curl_global_cleanup();
}

static const size_t MAX_ANSWER = 16u << 20;    // no answer we ask for is anywhere near this
static const size_t MAX_MESSAGE = 4u << 20;    // nor any WebSocket message

static size_t collect(char *p, size_t size, size_t n, void *ud)
{
	auto *out = static_cast<std::string *>(ud);
	if (out->size() + size * n > MAX_ANSWER)
		return 0;   // (curl stops: CURLE_WRITE_ERROR)
	out->append(p, size * n);
	return size * n;
}

HttpResult http(const std::string &method, const std::string &url, const std::vector<std::string> &headers,
		const std::string &body, long timeout_s)
{
	HttpResult r;
	if (g_abort) {
		r.error = "closing";
		return r;
	}
	CURL *c = curl_easy_init();
	if (!c) {
		r.error = "curl_easy_init failed";
		return r;
	}
	curl_slist *hs = nullptr;
	for (auto &h : headers)
		hs = curl_slist_append(hs, h.c_str());
	curl_easy_setopt(c, CURLOPT_URL, url.c_str());
	curl_easy_setopt(c, CURLOPT_PROTOCOLS_STR, "http,https");
	curl_easy_setopt(c, CURLOPT_HTTPHEADER, hs);
	curl_easy_setopt(c, CURLOPT_USERAGENT, user_agent());
	curl_easy_setopt(c, CURLOPT_TIMEOUT, timeout_s);
	curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 10L);
	curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);
	curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, collect);
	curl_easy_setopt(c, CURLOPT_WRITEDATA, &r.body);
	abortable(c);
	if (method == "POST") {
		curl_easy_setopt(c, CURLOPT_POST, 1L);
		curl_easy_setopt(c, CURLOPT_POSTFIELDS, body.c_str());
		curl_easy_setopt(c, CURLOPT_POSTFIELDSIZE, (long)body.size());
	} else if (method != "GET") {
		curl_easy_setopt(c, CURLOPT_CUSTOMREQUEST, method.c_str());
		if (!body.empty()) {
			curl_easy_setopt(c, CURLOPT_POSTFIELDS, body.c_str());
			curl_easy_setopt(c, CURLOPT_POSTFIELDSIZE, (long)body.size());
		}
	}
	CURLcode rc = curl_easy_perform(c);
	if (rc == CURLE_OK)
		curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &r.status);
	else
		r.error = curl_easy_strerror(rc);
	curl_slist_free_all(hs);
	curl_easy_cleanup(c);
	return r;
}

void net_last_word(const std::string &url, const std::vector<std::string> &headers, long timeout_ms)
{
	CURL *c = curl_easy_init();
	if (!c)
		return;
	curl_slist *hs = nullptr;
	for (auto &h : headers)
		hs = curl_slist_append(hs, h.c_str());
	std::string sink;
	curl_easy_setopt(c, CURLOPT_URL, url.c_str());
	curl_easy_setopt(c, CURLOPT_PROTOCOLS_STR, "http,https");
	curl_easy_setopt(c, CURLOPT_HTTPHEADER, hs);
	curl_easy_setopt(c, CURLOPT_USERAGENT, user_agent());
	curl_easy_setopt(c, CURLOPT_TIMEOUT_MS, timeout_ms);
	curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT_MS, timeout_ms);
	curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);
	curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, collect);
	curl_easy_setopt(c, CURLOPT_WRITEDATA, &sink);
	curl_easy_setopt(c, CURLOPT_POST, 1L);
	curl_easy_setopt(c, CURLOPT_POSTFIELDS, "");
	curl_easy_setopt(c, CURLOPT_POSTFIELDSIZE, 0L);
	curl_easy_perform(c);   // (not abortable: g_abort is already set)
	curl_slist_free_all(hs);
	curl_easy_cleanup(c);
}

namespace {
struct Download {
	FILE *f = nullptr;
	const std::function<bool(int64_t, int64_t)> *progress = nullptr;
	std::string error_body;   // what a refusing server said (kept small), instead of the file
	long status = 0;
	CURL *c = nullptr;
	bool cancelled = false;
};

size_t download_write(char *p, size_t size, size_t n, void *ud)
{
	auto *d = static_cast<Download *>(ud);
	if (!d->status)
		curl_easy_getinfo(d->c, CURLINFO_RESPONSE_CODE, &d->status);
	if (d->status < 200 || d->status >= 300) {
		if (d->error_body.size() < 4096)
			d->error_body.append(p, std::min<size_t>(size * n, 4096 - d->error_body.size()));
		return size * n;
	}
	return fwrite(p, size, n, d->f) == n ? size * n : 0;
}

int download_progress(void *ud, curl_off_t total, curl_off_t now, curl_off_t, curl_off_t)
{
	auto *d = static_cast<Download *>(ud);
	if (g_abort)
		return 1;
	if (d->progress && *d->progress && !(*d->progress)((int64_t)now, (int64_t)total)) {
		d->cancelled = true;
		return 1;
	}
	return 0;
}
} // namespace

HttpResult http_download(const std::string &url, const std::vector<std::string> &headers, const std::string &path,
			 const std::function<bool(int64_t, int64_t)> &progress, long timeout_s)
{
	HttpResult r;
	if (g_abort) {
		r.error = "closing";
		return r;
	}
	Download d;
	d.progress = &progress;
	d.f = os_fopen(path.c_str(), "wb");
	if (!d.f) {
		r.error = "can't write " + path;
		return r;
	}
	CURL *c = curl_easy_init();
	if (!c) {
		fclose(d.f);
		os_unlink(path.c_str());
		r.error = "curl_easy_init failed";
		return r;
	}
	d.c = c;
	curl_slist *hs = nullptr;
	for (auto &h : headers)
		hs = curl_slist_append(hs, h.c_str());
	curl_easy_setopt(c, CURLOPT_URL, url.c_str());
	curl_easy_setopt(c, CURLOPT_PROTOCOLS_STR, "http,https");
	curl_easy_setopt(c, CURLOPT_HTTPHEADER, hs);
	curl_easy_setopt(c, CURLOPT_USERAGENT, user_agent());
	curl_easy_setopt(c, CURLOPT_TIMEOUT, timeout_s);
	curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 10L);
	// give up on a stalled connection: under 1 KB/s for 30 s
	curl_easy_setopt(c, CURLOPT_LOW_SPEED_LIMIT, 1024L);
	curl_easy_setopt(c, CURLOPT_LOW_SPEED_TIME, 30L);
	curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);
	curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, download_write);
	curl_easy_setopt(c, CURLOPT_WRITEDATA, &d);
	curl_easy_setopt(c, CURLOPT_NOPROGRESS, 0L);
	curl_easy_setopt(c, CURLOPT_XFERINFOFUNCTION, download_progress);
	curl_easy_setopt(c, CURLOPT_XFERINFODATA, &d);
	CURLcode rc = curl_easy_perform(c);
	curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &r.status);
	bool good = rc == CURLE_OK && r.ok();
	if (fclose(d.f) != 0)
		good = false;
	if (!good) {
		os_unlink(path.c_str());
		if (d.cancelled)
			r.error = "cancelled";
		else if (rc != CURLE_OK)
			r.error = curl_easy_strerror(rc);
		else if (r.ok())
			r.error = "couldn't save the file";
		r.body = d.error_body;
		if (r.ok())
			r.status = 0;
	}
	curl_slist_free_all(hs);
	curl_easy_cleanup(c);
	return r;
}

namespace {
struct Stream {
	const std::function<bool(const char *, size_t)> *chunk = nullptr;
	const std::function<bool()> *keep_going = nullptr;
	std::string error_body;
	long status = 0;
	CURL *c = nullptr;
	bool stopped = false;
};

size_t stream_write(char *p, size_t size, size_t n, void *ud)
{
	auto *s = static_cast<Stream *>(ud);
	if (!s->status)
		curl_easy_getinfo(s->c, CURLINFO_RESPONSE_CODE, &s->status);
	if (s->status < 200 || s->status >= 300) {
		if (s->error_body.size() < 8192)
			s->error_body.append(p, std::min<size_t>(size * n, 8192 - s->error_body.size()));
		return size * n;
	}
	if (!(*s->chunk)(p, size * n)) {
		s->stopped = true;
		return 0;
	}
	return size * n;
}

int stream_progress(void *ud, curl_off_t, curl_off_t, curl_off_t, curl_off_t)
{
	auto *s = static_cast<Stream *>(ud);
	if (g_abort)
		return 1;
	if (*s->keep_going && !(*s->keep_going)()) {
		s->stopped = true;
		return 1;
	}
	return 0;
}
} // namespace

HttpResult http_stream(const std::string &url, const std::vector<std::string> &headers,
		       const std::function<bool(const char *, size_t)> &chunk, const std::function<bool()> &keep_going, long idle_s)
{
	HttpResult r;
	if (g_abort) {
		r.error = "closing";
		return r;
	}
	CURL *c = curl_easy_init();
	if (!c) {
		r.error = "curl_easy_init failed";
		return r;
	}
	Stream st;
	st.chunk = &chunk;
	st.keep_going = &keep_going;
	st.c = c;
	curl_slist *hs = nullptr;
	for (auto &h : headers)
		hs = curl_slist_append(hs, h.c_str());
	curl_easy_setopt(c, CURLOPT_URL, url.c_str());
	curl_easy_setopt(c, CURLOPT_PROTOCOLS_STR, "https");
	curl_easy_setopt(c, CURLOPT_HTTPHEADER, hs);
	curl_easy_setopt(c, CURLOPT_USERAGENT, user_agent());
	curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 15L);
	// (no overall timeout: it's meant to stay open) a connection nothing comes over for idle_s ends
	curl_easy_setopt(c, CURLOPT_LOW_SPEED_LIMIT, 1L);
	curl_easy_setopt(c, CURLOPT_LOW_SPEED_TIME, idle_s);
	curl_easy_setopt(c, CURLOPT_TCP_KEEPALIVE, 1L);   // (so a connection that died quietly is noticed)
	curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);
	curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, stream_write);
	curl_easy_setopt(c, CURLOPT_WRITEDATA, &st);
	curl_easy_setopt(c, CURLOPT_NOPROGRESS, 0L);
	curl_easy_setopt(c, CURLOPT_XFERINFOFUNCTION, stream_progress);
	curl_easy_setopt(c, CURLOPT_XFERINFODATA, &st);
	CURLcode rc = curl_easy_perform(c);
	curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &r.status);
	if (st.stopped)
		r.error = "stopped";
	else if (rc != CURLE_OK)
		r.error = curl_easy_strerror(rc);
	if (!r.ok())
		r.body = st.error_body;
	curl_slist_free_all(hs);
	curl_easy_cleanup(c);
	return r;
}

WebSocket::~WebSocket()
{
	close();
}

bool WebSocket::connect(const std::string &url, std::string &err)
{
	close();
	if (g_abort) {
		err = "closing";
		return false;
	}
	curl_ = curl_easy_init();
	if (!curl_) {
		err = "curl_easy_init failed";
		return false;
	}
	curl_easy_setopt(curl_, CURLOPT_URL, url.c_str());
	curl_easy_setopt(curl_, CURLOPT_PROTOCOLS_STR, "ws,wss");
	curl_easy_setopt(curl_, CURLOPT_CONNECT_ONLY, 2L);   // 2 = WebSocket
	curl_easy_setopt(curl_, CURLOPT_USERAGENT, user_agent());
	curl_easy_setopt(curl_, CURLOPT_CONNECTTIMEOUT, 15L);
	curl_easy_setopt(curl_, CURLOPT_NOSIGNAL, 1L);
	abortable(curl_);
	CURLcode rc = curl_easy_perform(curl_);
	if (rc != CURLE_OK) {
		err = curl_easy_strerror(rc);
		close();
		return false;
	}
	partial_.clear();
	return true;
}

void WebSocket::close()
{
	if (curl_) {
		size_t sent = 0;
		curl_ws_send(curl_, "", 0, &sent, 0, CURLWS_CLOSE);
		curl_easy_cleanup(curl_);
		curl_ = nullptr;
	}
}

bool WebSocket::send(const std::string &text)
{
	if (!curl_)
		return false;
	size_t sent = 0;
	return curl_ws_send(curl_, text.data(), text.size(), &sent, 0, CURLWS_TEXT) == CURLE_OK;
}

int WebSocket::recv(std::string &out, int wait_ms)
{
	if (!curl_)
		return -1;
	char buf[16384];
	double until = now_s() + wait_ms / 1000.0;
	for (;;) {
		size_t got = 0;
		const curl_ws_frame *meta = nullptr;
		CURLcode rc = curl_ws_recv(curl_, buf, sizeof buf, &got, &meta);
		if (rc == CURLE_AGAIN) {
			double left = until - now_s();
			if (left <= 0)
				return 0;
			curl_socket_t sock = CURL_SOCKET_BAD;
			curl_easy_getinfo(curl_, CURLINFO_ACTIVESOCKET, &sock);
			if (sock == CURL_SOCKET_BAD)
				return -1;
			fd_set rd;
			FD_ZERO(&rd);
			FD_SET(sock, &rd);
			timeval tv;
			int ms = (int)(left * 1000);
			if (ms > 250)
				ms = 250;   // wake up now and then so the caller can stop
			tv.tv_sec = ms / 1000;
			tv.tv_usec = (ms % 1000) * 1000;
			select((int)sock + 1, &rd, nullptr, nullptr, &tv);
			continue;
		}
		if (rc != CURLE_OK)
			return -1;
		if (!meta)
			continue;
		if (meta->flags & CURLWS_CLOSE)
			return -1;
		if (meta->flags & CURLWS_PING) {
			size_t sent = 0;
			curl_ws_send(curl_, buf, got, &sent, 0, CURLWS_PONG);
			continue;
		}
		if (meta->flags & (CURLWS_TEXT | CURLWS_BINARY | CURLWS_CONT)) {
			if (partial_.size() + got > MAX_MESSAGE)
				return -1;   // (the caller reconnects)
			partial_.append(buf, got);
			if (meta->bytesleft == 0 && !(meta->flags & CURLWS_CONT)) {
				out.swap(partial_);
				partial_.clear();
				return 1;
			}
		}
		if (now_s() > until)
			return 0;
	}
}

} // namespace obspet
