// Connections: the standard input, and TCP (lib/net.edoxa). A process that
// waits for data does not hold a worker (waitFd). Encrypted connections: tls.cpp
#include "rt.h"
#include "tls.h"

#include <arpa/inet.h>
#include <cctype>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

// Lives in the heap; all zero but fd at first
struct Conn {
  int fd;
  std::atomic<bool> closed;
  SpinLock lock;      // held during calls on fd, which do not block
  edoxaTerm *reading;  // channels with room for one message, used as locks:
  edoxaTerm *writing;  // one process at a time reads, and one writes
  std::string *input; // received, but not yet read
  bool eof;
  // Encrypted, which never changes; then a socket has tls and a listener has
  // context, until it is closed. Both are used with the lock.
  bool secure;
  Tls *tls;
  TlsContext *context;
};

static const size_t MaxMessage = (size_t)256 << 20;
static const size_t MaxLine = (size_t)64 << 20;

static int64_t intArg(edoxaTerm *t) {
  t = deref(t);
  if (t->tag != T_INT) {
    edoxa_fatal("instantiation error: an int is needed");
  }
  return t->i;
}
static std::string strArg(edoxaTerm *t) {
  t = deref(t);
  if (t->tag != T_STR) {
    edoxa_fatal("instantiation error: a string is needed");
  }
  return std::string(strView(t)); // zero bytes too
}
// A name for the system (a host, a file): it cannot hold a zero byte
static bool zeroIn(const std::string &s) { return s.find('\0') != std::string::npos; }
static int32_t zeroFail(const char *who, const std::string &s) {
  return ioFail(std::string(who) + ": a zero byte in \"" + s + "\"");
}
static Conn *connArg(edoxaTerm *t, HandleKind kind) {
  t = deref(t);
  if (t->tag != T_HANDLE || t->ctor() != kind) {
    edoxa_fatal(kind == HD_SOCKET ? "instantiation error: a socket is needed"
                              : "instantiation error: a listener is needed");
  }
  return (Conn *)t->name();
}

static Conn *newConn(int fd) {
  Conn *C = (Conn *)edoxa_alloc(sizeof(Conn));
  C->fd = fd;
  C->reading = newChannel(1);
  C->writing = newChannel(1);
  C->input = new std::string;
  return C;
}

static void lockChan(edoxaTerm *c) {
  int32_t kind = 1;
  edoxaTerm *msg = edoxa_int(0);
  edoxa_select(1, &kind, &c, &msg);
}
static void unlockChan(edoxaTerm *c) { takeLetter(c); } // also when cancelled

// Wait until fd is ready. false: the connection was closed, or this process
// has been cancelled; it ends when the caller has unlocked the connection.
static bool waitConn(Conn *C, bool write) {
  return !C->closed && waitFd(C->fd, write, &C->closed) && !C->closed;
}

// The same for an encrypted connection, which may have to send before it can
// receive, and may hold data that has been received already
static bool fillTls(Conn *C, std::string &error) {
  char buf[16384];
  for (;;) {
    TlsWant want;
    size_t n = 0;
    {
      std::lock_guard<SpinLock> G(C->lock);
      want = C->closed ? TlsWant::Closed : tlsRead(C->tls, buf, sizeof buf, n, error);
    }
    switch (want) {
    case TlsWant::Nothing:
      C->input->append(buf, n);
      return true;
    case TlsWant::Read:
    case TlsWant::Write:
      if (!waitConn(C, want == TlsWant::Write)) {
        error = C->closed ? "the connection is closed" : "end of input";
        return false;
      }
      break;
    case TlsWant::End:
      C->eof = true;
      error = "end of input";
      return false;
    case TlsWant::Closed:
      error = "the connection is closed";
      return false;
    case TlsWant::Error:
      return false;
    }
  }
}

// Receive more. false: at the end, or an error
static bool fill(Conn *C, std::string &error) {
  if (C->secure && !C->eof) {
    return fillTls(C, error);
  }
  if (C->eof || !waitConn(C, false)) {
    error = C->closed ? "the connection is closed" : "end of input";
    return false;
  }
  char buf[65536];
  ssize_t n;
  {
    std::lock_guard<SpinLock> G(C->lock);
    if (C->closed) {
      error = "the connection is closed";
      return false;
    }
    n = read(C->fd, buf, sizeof buf);
  }
  if (n < 0) {
    if (errno == EAGAIN || errno == EINTR) {
      return true;
    }
    error = strerror(errno);
    return false;
  }
  if (n == 0) {
    C->eof = true;
    error = "end of input";
    return false;
  }
  C->input->append(buf, (size_t)n);
  return true;
}

// One process at a time reads: take() removes what it wants from the input,
// and says whether it could; `ended` when there will be no more
template <class F> static int32_t receive(Conn *C, F take) {
  lockChan(C->reading);
  std::string error;
  bool ok, more = true;
  // not `ended` after an error: what has arrived may be cut off
  while (!(ok = take(*C->input, C->eof, error)) && more && error.empty()) {
    more = fill(C, error);
    if (!more && C->eof) {
      error.clear();
    }
  }
  unlockChan(C->reading);
  return ok ? 1 : ioFail(error.empty() ? "end of input" : error);
}

static int32_t receiveLine(Conn *C, edoxaTerm *out) {
  std::string s;
  size_t seen = 0;
  int32_t ok = receive(C, [&](std::string &in, bool ended, std::string &error) {
    size_t j = in.find('\n', seen);
    if (j == std::string::npos && !(ended && !in.empty())) {
      seen = in.size();
      if (seen > MaxLine) {
        error = "the line is too long";
      }
      return false;
    }
    s = in.substr(0, j);
    in.erase(0, j == std::string::npos ? j : j + 1);
    return true;
  });
  if (!ok) {
    return 0;
  }
  if (!s.empty() && s.back() == '\r') {
    s.pop_back();
  }
  return edoxa_unify(out, stringTerm(s));
}

extern "C" int32_t edoxa_io_read_line(edoxaTerm **a) {
  static Conn *In = nullptr;
  static std::mutex Mu;
  fflush(stdout);
  Conn *C;
  {
    Conn *New = newConn(0);
    std::lock_guard<std::mutex> L(Mu);
    if (!In) {
      In = New;
      gcRoot(In);
    }
    C = In;
  }
  return receiveLine(C, a[0]);
}

// ---------------------------------------------------------------------------
// TCP

static void prepare(int fd) {
  fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) | O_NONBLOCK);
  fcntl(fd, F_SETFD, FD_CLOEXEC);
}

static edoxaTerm *newSocket(int fd, HandleKind kind, Tls *tls = nullptr, TlsContext *context = nullptr) {
  static std::atomic<int64_t> Counter{0};
  prepare(fd);
  if (kind == HD_SOCKET) {
    int one = 1;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
  }
  Conn *C = newConn(fd);
  C->secure = tls || context;
  C->tls = tls;
  C->context = context;
  return newHandle(kind, ++Counter, C);
}

struct Addresses {
  addrinfo *list = nullptr;
  ~Addresses() {
    if (list) {
      freeaddrinfo(list);
    }
  }
};

static bool lookUp(const std::string &host, int64_t port, bool passive, Addresses &A, std::string &error) {
  if (port < 0 || port > 65535) {
    error = "no such port: " + std::to_string(port);
    return false;
  }
  int e = 0;
  blockingCall([&] {
    addrinfo hints{};
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = passive ? AI_PASSIVE : 0;
    e = getaddrinfo(host.empty() ? nullptr : host.c_str(), std::to_string(port).c_str(), &hints, &A.list);
  });
  if (e) {
    error = host + ": " + gai_strerror(e);
  }
  return !e;
}

// listen Host Port L; Host "" is every address of this machine
// A listener, or -1
static int listenAt(const std::string &host, int64_t port, std::string &error) {
  int fd = -1;
  {
    Addresses A;
    if (lookUp(host, port, true, A, error)) {
      for (addrinfo *i = A.list; i && fd < 0; i = i->ai_next) {
        fd = socket(i->ai_family, i->ai_socktype, i->ai_protocol);
        int one = 1;
        if (fd >= 0) {
          setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
        }
        if (fd < 0 || bind(fd, i->ai_addr, i->ai_addrlen) || listen(fd, 1024)) {
          error = strerror(errno);
          if (fd >= 0) {
            close(fd);
          }
          fd = -1;
        }
      }
    }
  }
  return fd;
}

extern "C" int32_t edoxa_net_listen(edoxaTerm **a) {
  std::string host = strArg(a[0]), error;
  if (zeroIn(host)) {
    return zeroFail("listen", host);
  }
  int fd = listenAt(host, intArg(a[1]), error);
  return fd < 0 ? ioFail("listen: " + error) : edoxa_unify(a[2], newSocket(fd, HD_LISTENER));
}

// listen_tls Host Port Certificate Key L: the files of the server's certificate,
// followed by those that vouch for it, and of its key
extern "C" int32_t edoxa_net_listen_tls(edoxaTerm **a) {
  std::string host = strArg(a[0]), cert = strArg(a[2]), key = strArg(a[3]), error;
  for (auto *n : {&host, &cert, &key}) {
    if (zeroIn(*n)) {
      return zeroFail("listen_tls", *n);
    }
  }
  TlsContext *context = tlsServerContext(cert, key, error);
  int fd = context ? listenAt(host, intArg(a[1]), error) : -1;
  if (fd < 0) {
    if (context) {
      tlsFreeContext(context);
    }
    return ioFail("listen_tls: " + error);
  }
  return edoxa_unify(a[4], newSocket(fd, HD_LISTENER, nullptr, context));
}

// port L P: the port, e.g. the one chosen by the system for port 0
extern "C" int32_t edoxa_net_port(edoxaTerm **a) {
  Conn *C = connArg(a[0], HD_LISTENER);
  sockaddr_storage s;
  socklen_t n = sizeof s;
  bool ok;
  {
    std::lock_guard<SpinLock> G(C->lock);
    ok = !C->closed && getsockname(C->fd, (sockaddr *)&s, &n) == 0;
  }
  if (!ok) {
    edoxa_fatal("port: the listener is closed");
  }
  return edoxa_unify(a[1], edoxa_int(ntohs(s.ss_family == AF_INET6 ? ((sockaddr_in6 *)&s)->sin6_port
                                                          : ((sockaddr_in *)&s)->sin_port)));
}

extern "C" int32_t edoxa_net_accept(edoxaTerm **a) {
  Conn *C = connArg(a[0], HD_LISTENER);
  for (;;) {
    bool ready = waitConn(C, false);
    int fd = -1, e = 0;
    if (ready) {
      std::lock_guard<SpinLock> G(C->lock);
      if (!C->closed) {
        fd = accept(C->fd, nullptr, nullptr);
        e = errno;
      }
    }
    if (fd >= 0) {
      prepare(fd);
      Tls *tls = nullptr;
      if (C->secure) {
        // only prepared here: the handshake takes place when the connection is
        // used, so a slow client does not hold up the others
        std::string error = "the listener is closed";
        {
          std::lock_guard<SpinLock> G(C->lock);
          tls = C->closed ? nullptr : tlsAccept(C->context, fd, error);
        }
        if (!tls) {
          close(fd);
          return ioFail("accept: " + error);
        }
      }
      return edoxa_unify(a[1], newSocket(fd, HD_SOCKET, tls));
    }
    gcSafepoint(false); // ends here if it has been cancelled
    if (C->closed) {
      return ioFail("accept: the listener is closed");
    }
    if (e && e != EAGAIN && e != EINTR && e != ECONNABORTED) {
      return ioFail(std::string("accept: ") + strerror(e));
    }
  }
}

// A connection to host, or -1
static int dial(const std::string &host, int64_t port, std::string &error) {
  Addresses A;
  error = "no address";
  if (!lookUp(host, port, false, A, error)) {
    return -1;
  }
  for (addrinfo *i = A.list; i; i = i->ai_next) {
    int fd = socket(i->ai_family, i->ai_socktype, i->ai_protocol);
    if (fd < 0) {
      error = strerror(errno);
      continue;
    }
    prepare(fd);
    int e = connect(fd, i->ai_addr, i->ai_addrlen) ? errno : 0;
    if (e == EINPROGRESS || e == EINTR) {
      bool go = waitFd(fd, true, nullptr);
      socklen_t n = sizeof e;
      getsockopt(fd, SOL_SOCKET, SO_ERROR, &e, &n);
      if (!go) {
        close(fd);
        gcSafepoint(false);
      }
    }
    if (!e) {
      return fd;
    }
    close(fd);
    error = strerror(e);
  }
  return -1;
}

static int32_t connectFailed(const std::string &host, int64_t port, const std::string &error) {
  return ioFail("connect " + host + " " + std::to_string(port) + ": " + error);
}

extern "C" int32_t edoxa_net_connect(edoxaTerm **a) {
  std::string host = strArg(a[0]), error;
  if (zeroIn(host)) {
    return zeroFail("connect", host);
  }
  int64_t port = intArg(a[1]);
  int fd = dial(host, port, error);
  return fd < 0 ? connectFailed(host, port, error) : edoxa_unify(a[2], newSocket(fd, HD_SOCKET));
}

static void closeConn(Conn *C) {
  bool was;
  {
    std::lock_guard<SpinLock> G(C->lock);
    was = C->closed.exchange(true);
    if (!was && C->tls) {
      tlsClose(C->tls);
      C->tls = nullptr;
    }
    if (!was && C->context) {
      tlsFreeContext(C->context);
      C->context = nullptr;
    }
  }
  if (!was) {
    closeFd(C->fd); // processes that wait for it find it closed
  }
}

static int32_t sendAll(Conn *C, const std::string &s) {
  lockChan(C->writing);
  size_t at = 0;
  std::string error;
  while (at < s.size() && error.empty()) {
    ssize_t n = -1;
    int e = EPIPE;
    bool toWrite = true;
    {
      std::lock_guard<SpinLock> G(C->lock);
      if (!C->closed && C->secure) {
        size_t done = 0;
        TlsWant want = tlsWrite(C->tls, s.data() + at, s.size() - at, done, error);
        n = want == TlsWant::Nothing ? (ssize_t)done : -1;
        e = EAGAIN;
        toWrite = want != TlsWant::Read;
      } else if (!C->closed) {
        n = write(C->fd, s.data() + at, s.size() - at);
        e = errno;
      }
    }
    if (!error.empty()) {
      break;
    }
    if (n >= 0) {
      at += (size_t)n;
    } else if (C->closed) {
      error = "the connection is closed";
    } else if (e == EAGAIN) {
      if (!waitConn(C, toWrite) && !C->closed) {
        // cancelled in the middle of a message: the rest would be misread
        closeConn(C);
        error = "cancelled";
      }
    } else if (e != EINTR) {
      error = strerror(e);
    }
  }
  unlockChan(C->writing);
  return error.empty() ? 1 : ioFail("send: " + error);
}

// connect_tls_with Ca Host Port S. Ca: a file with the certificates to trust,
// or "" for those that the system trusts
// An encrypted connection to host, after the handshake; nullptr and error if
// there is none. Bad context: *contextFailed is set.
static edoxaTerm *openTls(const std::string &ca, const std::string &host, int64_t port, std::string &error,
                         bool *contextFailed = nullptr) {
  TlsContext *context = tlsClientContext(ca, error);
  if (!context) {
    if (contextFailed) {
      *contextFailed = true;
    }
    return nullptr;
  }
  int fd = dial(host, port, error);
  Tls *tls = fd < 0 ? nullptr : tlsConnect(context, fd, host, error);
  tlsFreeContext(context); // tls keeps what it needs
  if (!tls) {
    if (fd >= 0) {
      close(fd);
    }
    return nullptr;
  }
  edoxaTerm *S = newSocket(fd, HD_SOCKET, tls);
  Conn *C = (Conn *)S->name();
  for (;;) { // nobody else has the connection
    TlsWant want = tlsHandshake(tls, error);
    if (want == TlsWant::Nothing) {
      return S;
    }
    bool cancelled = want != TlsWant::Error && !waitConn(C, want == TlsWant::Write);
    if (want == TlsWant::Error || cancelled) {
      closeConn(C);
      gcSafepoint(false); // ends here if it has been cancelled
      if (cancelled) {
        error = "cancelled";
      }
      return nullptr;
    }
  }
}

extern "C" int32_t edoxa_net_connect_tls(edoxaTerm **a) {
  std::string ca = strArg(a[0]), host = strArg(a[1]), error;
  if (zeroIn(ca) || zeroIn(host)) {
    return zeroFail("connect_tls", zeroIn(ca) ? ca : host);
  }
  int64_t port = intArg(a[2]);
  bool badContext = false;
  edoxaTerm *S = openTls(ca, host, port, error, &badContext);
  if (!S) {
    return badContext ? ioFail("connect_tls: " + error) : connectFailed(host, port, error);
  }
  return edoxa_unify(a[3], S);
}

extern "C" int32_t edoxa_net_send(edoxaTerm **a) { return sendAll(connArg(a[0], HD_SOCKET), strArg(a[1])); }

extern "C" int32_t edoxa_net_receive_line(edoxaTerm **a) { return receiveLine(connArg(a[0], HD_SOCKET), a[1]); }

// receive_text S N Text: N bytes; fewer only at the end
extern "C" int32_t edoxa_net_receive(edoxaTerm **a) {
  size_t want = (size_t)std::max<int64_t>(intArg(a[1]), 0);
  std::string s;
  int32_t ok = receive(connArg(a[0], HD_SOCKET), [&](std::string &in, bool ended, std::string &) {
    if (in.size() < want && !(ended && !in.empty())) {
      return false;
    }
    s = in.substr(0, want);
    in.erase(0, want);
    return true;
  });
  return ok && edoxa_unify(a[2], stringTerm(s));
}

extern "C" int32_t edoxa_net_close(edoxaTerm **a) {
  edoxaTerm *t = deref(a[0]);
  closeConn(connArg(t, t->tag == T_HANDLE && t->ctor() == HD_LISTENER ? HD_LISTENER : HD_SOCKET));
  return 1;
}

// A term on a connection: its length in decimal, a newline, and its encoding
extern "C" int32_t edoxa_net_send_term(edoxaTerm **a) {
  std::string s = encodeTerm(a[1]);
  if (s.size() > MaxMessage) {
    edoxa_fatal("send_term: the term is too large");
  }
  return sendAll(connArg(a[0], HD_SOCKET), std::to_string(s.size()) + "\n" + s);
}

extern "C" int32_t edoxa_net_receive_term(edoxaTerm **a) {
  Conn *C = connArg(a[0], HD_SOCKET);
  std::string s, error;
  int32_t ok = receive(C, [&](std::string &in, bool ended, std::string &error) {
    size_t j = in.find('\n');
    if (j == std::string::npos ? in.size() > 12 : j > 12) {
      error = "not a term";
      return false;
    }
    if (j != std::string::npos) {
      char *end;
      size_t n = strtoul(in.c_str(), &end, 10);
      if (j == 0 || end != in.c_str() + j || !isdigit((unsigned char)in[0]) || n > MaxMessage) {
        error = "not a term";
        return false;
      }
      if (in.size() - j - 1 >= n) {
        s = in.substr(j + 1, n);
        in.erase(0, j + 1 + n);
        return true;
      }
    }
    if (ended && !in.empty()) {
      error = "the connection ended in the middle of a term";
    }
    return false;
  });
  if (!ok) {
    return 0;
  }
  edoxaTerm *t = decodeTerm(s, strArg(a[2]).c_str(), error);
  return t ? edoxa_unify(a[1], t) : ioFail("receive_term: " + error);
}

extern "C" int32_t edoxa_encode_term(edoxaTerm **a) { return edoxa_unify(a[1], stringTerm(encodeTerm(a[0]))); }
extern "C" int32_t edoxa_decode_term(edoxaTerm **a) {
  std::string error;
  edoxaTerm *t = decodeTerm(strArg(a[0]), strArg(a[2]).c_str(), error);
  return t ? edoxa_unify(a[1], t) : ioFail("decode_term: " + error);
}

// ---------------------------------------------------------------------------
// HTTP/1.1 client (lib/http.edoxa), on the connections above: a process that
// waits for a server does not hold a worker, and can be cancelled (within).
// One request a connection (Connection: close). The body may come with a
// Content-Length, in chunks, or up to the end of the connection. No
// compression is asked for, so none is sent. Redirections are followed.

static const size_t MaxHead = (size_t)1 << 20;

struct Url {
  bool secure = false;
  std::string host;      // without brackets
  std::string authority; // host[:port] as written, for Host and relative URLs
  int64_t port = 0;
  std::string target; // path and query, at least "/"
};

static std::string lowered(std::string s) {
  for (char &c : s) {
    c = (char)tolower((unsigned char)c);
  }
  return s;
}

static bool parseUrl(const std::string &u, Url &U, std::string &error) {
  size_t p = u.find("://");
  std::string scheme = p == std::string::npos ? "" : lowered(u.substr(0, p));
  if (scheme == "http" || scheme == "https") {
    U.secure = scheme == "https";
    U.port = U.secure ? 443 : 80;
  } else {
    error = p == std::string::npos ? "not an absolute URL: " + u : "not an http or https URL: " + u;
    return false;
  }
  size_t start = p + 3, end = u.find_first_of("/?#", start);
  U.authority = u.substr(start, end == std::string::npos ? std::string::npos : end - start);
  std::string port;
  if (U.authority.find('@') != std::string::npos) {
    error = "a user name in a URL is not supported: " + u;
    return false;
  }
  if (!U.authority.empty() && U.authority[0] == '[') { // [IPv6]:port
    size_t r = U.authority.find(']');
    if (r == std::string::npos || (r + 1 < U.authority.size() && U.authority[r + 1] != ':')) {
      error = "bad host in " + u;
      return false;
    }
    U.host = U.authority.substr(1, r - 1);
    port = r + 1 < U.authority.size() ? U.authority.substr(r + 2) : "";
  } else {
    size_t c = U.authority.rfind(':');
    U.host = U.authority.substr(0, c);
    port = c == std::string::npos ? "" : U.authority.substr(c + 1);
  }
  if (U.host.empty()) {
    error = "no host in " + u;
    return false;
  }
  if (!port.empty()) {
    if (port.size() > 5 || port.find_first_not_of("0123456789") != std::string::npos) {
      error = "bad port in " + u;
      return false;
    }
    U.port = atoi(port.c_str());
  }
  std::string rest = end == std::string::npos ? "" : u.substr(end);
  size_t hash = rest.find('#');
  if (hash != std::string::npos) {
    rest.resize(hash);
  }
  U.target = rest.empty() || rest[0] == '?' ? "/" + rest : rest;
  return true;
}

// The URL that loc, the Location of a redirection, names from U
static std::string resolveUrl(const Url &U, const std::string &loc) {
  std::string scheme = U.secure ? "https:" : "http:";
  if (loc.find("://") != std::string::npos) {
    return loc;
  }
  if (loc.compare(0, 2, "//") == 0) {
    return scheme + loc;
  }
  std::string base = scheme + "//" + U.authority;
  if (!loc.empty() && loc[0] == '/') {
    return base + loc;
  }
  std::string dir = U.target.substr(0, U.target.find('?'));
  dir = dir.substr(0, dir.rfind('/') + 1);
  return base + dir + loc;
}

// Read a line (without its end) / n bytes / everything up to the end
static bool httpLine(Conn *C, std::string &line) {
  return receive(C, [&](std::string &in, bool ended, std::string &error) {
           size_t j = in.find('\n');
           if (j == std::string::npos) {
             if (in.size() > MaxHead) {
               error = "a line of the response is too long";
             } else if (ended) {
               error = "the connection ended in the middle of the response";
             }
             return false;
           }
           line = in.substr(0, j > 0 && in[j - 1] == '\r' ? j - 1 : j);
           in.erase(0, j + 1);
           return true;
         }) != 0;
}
static bool httpBytes(Conn *C, size_t n, std::string &out) {
  return receive(C, [&](std::string &in, bool ended, std::string &error) {
           if (in.size() < n) {
             if (ended) {
               error = "the connection ended in the middle of the body";
             }
             return false;
           }
           out.append(in, 0, n);
           in.erase(0, n);
           return true;
         }) != 0;
}
static bool httpRest(Conn *C, std::string &out) {
  return receive(C, [&](std::string &in, bool ended, std::string &error) {
           out += in;
           in.clear();
           if (out.size() > MaxMessage) {
             error = "the body is too long";
             return false;
           }
           return ended;
         }) != 0;
}

struct HttpReply {
  int64_t status = 0;
  std::vector<std::pair<std::string, std::string>> headers; // names in lower case
  std::string body;
  std::string header(const std::string &name) const {
    for (auto &h : headers) {
      if (h.first == name) {
        return h.second;
      }
    }
    return "";
  }
};

// One exchange on the connection C; false: io_error has been set
static bool httpExchange(Conn *C, const std::string &method, const std::string &request, HttpReply &R) {
  if (!sendAll(C, request)) {
    return false;
  }
  std::string line;
  do { // a 1xx response comes before the real one
    R.headers.clear();
    if (!httpLine(C, line)) {
      return false;
    }
    if (line.compare(0, 5, "HTTP/") != 0 || line.size() < 12 || !isdigit((unsigned char)line[9])) {
      ioFail("not an HTTP response: " + line.substr(0, 80));
      return false;
    }
    R.status = atoi(line.c_str() + 9);
    size_t total = 0;
    while (httpLine(C, line) && !line.empty()) {
      if ((total += line.size()) > MaxHead) {
        ioFail("the headers of the response are too long");
        return false;
      }
      size_t c = line.find(':');
      if (c == std::string::npos) {
        continue;
      }
      std::string v = line.substr(c + 1);
      size_t b = v.find_first_not_of(" \t"), e = v.find_last_not_of(" \t");
      R.headers.emplace_back(lowered(line.substr(0, c)), b == std::string::npos ? "" : v.substr(b, e - b + 1));
    }
    if (!line.empty()) {
      return false;
    }
  } while (R.status >= 100 && R.status < 200);
  if (method == "HEAD" || R.status == 204 || R.status == 304) {
    return true;
  }
  if (lowered(R.header("transfer-encoding")).find("chunked") != std::string::npos) {
    for (;;) {
      if (!httpLine(C, line)) {
        return false;
      }
      char *end;
      unsigned long long n = strtoull(line.c_str(), &end, 16);
      if (end == line.c_str()) {
        ioFail("a bad chunk in the response: " + line.substr(0, 40));
        return false;
      }
      if (n == 0) {
        while (httpLine(C, line) && !line.empty()) { // the trailer
        }
        return line.empty();
      }
      if (R.body.size() + n > MaxMessage) {
        ioFail("the body is too long");
        return false;
      }
      std::string crlf;
      if (!httpBytes(C, (size_t)n, R.body) || !httpLine(C, crlf)) {
        return false;
      }
    }
  }
  std::string length = R.header("content-length");
  if (!length.empty()) {
    unsigned long long n = strtoull(length.c_str(), nullptr, 10);
    if (n > MaxMessage) {
      ioFail("the body is too long");
      return false;
    }
    return httpBytes(C, (size_t)n, R.body);
  }
  return httpRest(C, R.body);
}

static bool isToken(const std::string &s) {
  if (s.empty()) {
    return false;
  }
  for (unsigned char c : s) {
    if (c <= ' ' || c >= 127 || strchr("()<>@,;:\\\"/[]?={}", c)) {
      return false;
    }
  }
  return true;
}

// http_exchange Method Url Headers Body Ca Redirects Status RHeaders RBody
// Ca: a file of certificates to trust for https, or "" for the system's.
// Redirects: how many redirections to follow at most.
extern "C" int32_t edoxa_http(edoxaTerm **a) {
  std::string method = strArg(a[0]), url = strArg(a[1]), body = strArg(a[3]), ca = strArg(a[4]), error;
  int64_t redirects = intArg(a[5]);
  edoxaVec hs;
  if (!listToVector(a[2], hs)) {
    edoxa_fatal("http: the headers are not a list");
  }
  std::vector<std::pair<std::string, std::string>> headers;
  for (edoxaTerm *h : hs) {
    h = deref(h);
    if (h->tag != T_STRUCT || h->arity != 2) {
      edoxa_fatal("http: a header is not a pair");
    }
    std::string n = strArg(h->args()[0]), v = strArg(h->args()[1]);
    if (!isToken(n) || v.find_first_of(std::string("\r\n\0", 3)) != std::string::npos) {
      return ioFail("http: not a header: " + n);
    }
    headers.emplace_back(n, v);
  }
  if (!isToken(method)) {
    return ioFail("http: not a method: " + method);
  }
  if (zeroIn(url) || zeroIn(ca)) {
    return zeroFail("http", zeroIn(url) ? url : ca);
  }
  HttpReply R;
  for (int64_t hop = 0;; ++hop) {
    Url U;
    if (!parseUrl(url, U, error)) {
      return ioFail("http: " + error);
    }
    bool has[3] = {false, false, false}; // user-agent, accept, content-length
    std::string req = method + " " + U.target + " HTTP/1.1\r\nHost: " + U.authority + "\r\n";
    for (auto &h : headers) {
      std::string n = lowered(h.first);
      has[0] |= n == "user-agent";
      has[1] |= n == "accept";
      has[2] |= n == "content-length";
      if (n != "host" && n != "connection") {
        req += h.first + ": " + h.second + "\r\n";
      }
    }
    req += has[0] ? "" : "User-Agent: edoxa\r\n";
    req += has[1] ? "" : "Accept: */*\r\n";
    if (!has[2] && (!body.empty() || method == "POST" || method == "PUT" || method == "PATCH")) {
      req += "Content-Length: " + std::to_string(body.size()) + "\r\n";
    }
    req += "Connection: close\r\n\r\n" + body;

    edoxaTerm *S = U.secure ? openTls(ca, U.host, U.port, error) : nullptr;
    if (!U.secure) {
      int fd = dial(U.host, U.port, error);
      S = fd < 0 ? nullptr : newSocket(fd, HD_SOCKET);
    }
    if (!S) {
      return ioFail("http: " + url + ": " + error);
    }
    Conn *C = (Conn *)S->name();
    R = HttpReply();
    bool ok = httpExchange(C, method, req, R);
    closeConn(C);
    if (!ok) {
      std::string &e = ioError();
      e = "http: " + url + ": " + e;
      return 0;
    }
    std::string loc = R.header("location");
    bool moved = R.status == 301 || R.status == 302 || R.status == 303 || R.status == 307 || R.status == 308;
    if (!moved || loc.empty() || hop >= redirects) {
      break;
    }
    std::string next = resolveUrl(U, loc);
    Url N;
    if (parseUrl(next, N, error) && lowered(N.host) != lowered(U.host)) {
      // credentials are not sent to another host
      std::vector<std::pair<std::string, std::string>> kept;
      for (auto &h : headers) {
        std::string n = lowered(h.first);
        if (n != "authorization" && n != "cookie") {
          kept.push_back(h);
        }
      }
      headers.swap(kept);
    }
    if (R.status == 303 || ((R.status == 301 || R.status == 302) && method != "GET" && method != "HEAD")) {
      method = method == "HEAD" ? "HEAD" : "GET";
      body.clear();
      std::vector<std::pair<std::string, std::string>> kept;
      for (auto &h : headers) {
        std::string n = lowered(h.first);
        if (n != "content-type" && n != "content-length") {
          kept.push_back(h);
        }
      }
      headers.swap(kept);
    }
    url = next;
  }
  edoxaVec xs;
  for (auto &h : R.headers) {
    edoxaTerm *p[2];
    p[0] = stringTerm(h.first);
    p[1] = stringTerm(h.second);
    xs.push_back(structOf(EDOXA_CTOR("pr", 0), 2, p));
  }
  edoxaTerm *list = edoxa_list(xs);
  edoxaTerm *bodyTerm = stringTerm(R.body);
  return edoxa_unify(a[6], edoxa_int(R.status)) && edoxa_unify(a[7], list) && edoxa_unify(a[8], bodyTerm);
}

// io_fail Msg: fails, and io_error then gives Msg
extern "C" int32_t edoxa_io_fail(edoxaTerm **a) { return ioFail(strArg(a[0])); }
