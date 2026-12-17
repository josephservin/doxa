// Connections: the standard input, and TCP (lib/net.doxa). A process that
// waits for data does not hold a worker (waitFd).
#include "rt.h"

#include <arpa/inet.h>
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
  doxaTerm *reading;  // channels with room for one message, used as locks:
  doxaTerm *writing;  // one process at a time reads, and one writes
  std::string *input; // received, but not yet read
  bool eof;
};

static const size_t MaxMessage = (size_t)256 << 20;
static const size_t MaxLine = (size_t)64 << 20;

static int64_t intArg(doxaTerm *t) {
  t = deref(t);
  if (t->tag != T_INT) {
    doxa_fatal("instantiation error: an int is needed");
  }
  return t->i;
}
static std::string strArg(doxaTerm *t) {
  t = deref(t);
  if (t->tag != T_STR) {
    doxa_fatal("instantiation error: a string is needed");
  }
  return t->name;
}
static Conn *connArg(doxaTerm *t, HandleKind kind) {
  t = deref(t);
  if (t->tag != T_HANDLE || t->ctor != kind) {
    doxa_fatal(kind == HD_SOCKET ? "instantiation error: a socket is needed"
                              : "instantiation error: a listener is needed");
  }
  return (Conn *)t->name;
}

static Conn *newConn(int fd) {
  Conn *C = (Conn *)doxa_alloc(sizeof(Conn));
  C->fd = fd;
  C->reading = newChannel(1);
  C->writing = newChannel(1);
  C->input = new std::string;
  return C;
}

static void lockChan(doxaTerm *c) {
  int32_t kind = 1;
  doxaTerm *msg = doxa_int(0);
  doxa_select(1, &kind, &c, &msg);
}
static void unlockChan(doxaTerm *c) { takeLetter(c); } // also when cancelled

// Wait until fd is ready. false: the connection was closed, or this process
// has been cancelled; it ends when the caller has unlocked the connection.
static bool waitConn(Conn *C, bool write) {
  return !C->closed && waitFd(C->fd, write, &C->closed) && !C->closed;
}

// Receive more. false: at the end, or an error
static bool fill(Conn *C, std::string &error) {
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
  while (!(ok = take(*C->input, !more, error)) && more && error.empty()) {
    more = fill(C, error);
    if (!more && C->eof) {
      error.clear();
    }
  }
  unlockChan(C->reading);
  return ok ? 1 : ioFail(error.empty() ? "end of input" : error);
}

static int32_t receiveLine(Conn *C, doxaTerm *out) {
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
  if (s.find('\0') != std::string::npos) {
    return ioFail("the line contains a null character");
  }
  return doxa_unify(out, stringTerm(s));
}

extern "C" int32_t doxa_io_read_line(doxaTerm **a) {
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

static doxaTerm *newSocket(int fd, HandleKind kind) {
  static std::atomic<int64_t> Counter{0};
  prepare(fd);
  if (kind == HD_SOCKET) {
    int one = 1;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
  }
  return newHandle(kind, ++Counter, newConn(fd));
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
extern "C" int32_t doxa_net_listen(doxaTerm **a) {
  std::string host = strArg(a[0]), error;
  int fd = -1;
  {
    Addresses A;
    if (lookUp(host, intArg(a[1]), true, A, error)) {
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
  if (fd < 0) {
    return ioFail("listen: " + error);
  }
  return doxa_unify(a[2], newSocket(fd, HD_LISTENER));
}

// port L P: the port, e.g. the one chosen by the system for port 0
extern "C" int32_t doxa_net_port(doxaTerm **a) {
  Conn *C = connArg(a[0], HD_LISTENER);
  sockaddr_storage s;
  socklen_t n = sizeof s;
  bool ok;
  {
    std::lock_guard<SpinLock> G(C->lock);
    ok = !C->closed && getsockname(C->fd, (sockaddr *)&s, &n) == 0;
  }
  if (!ok) {
    doxa_fatal("port: the listener is closed");
  }
  return doxa_unify(a[1], doxa_int(ntohs(s.ss_family == AF_INET6 ? ((sockaddr_in6 *)&s)->sin6_port
                                                          : ((sockaddr_in *)&s)->sin_port)));
}

extern "C" int32_t doxa_net_accept(doxaTerm **a) {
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
      return doxa_unify(a[1], newSocket(fd, HD_SOCKET));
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

extern "C" int32_t doxa_net_connect(doxaTerm **a) {
  std::string host = strArg(a[0]), error = "no address";
  int64_t port = intArg(a[1]);
  Addresses A;
  if (!lookUp(host, port, false, A, error)) {
    return ioFail("connect: " + error);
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
      return doxa_unify(a[2], newSocket(fd, HD_SOCKET));
    }
    close(fd);
    error = strerror(e);
  }
  return ioFail("connect " + host + " " + std::to_string(port) + ": " + error);
}

static void closeConn(Conn *C) {
  bool was;
  {
    std::lock_guard<SpinLock> G(C->lock);
    was = C->closed.exchange(true);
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
    {
      std::lock_guard<SpinLock> G(C->lock);
      if (!C->closed) {
        n = write(C->fd, s.data() + at, s.size() - at);
        e = errno;
      }
    }
    if (n >= 0) {
      at += (size_t)n;
    } else if (C->closed) {
      error = "the connection is closed";
    } else if (e == EAGAIN) {
      if (!waitConn(C, true) && !C->closed) {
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

extern "C" int32_t doxa_net_send(doxaTerm **a) { return sendAll(connArg(a[0], HD_SOCKET), strArg(a[1])); }

extern "C" int32_t doxa_net_receive_line(doxaTerm **a) { return receiveLine(connArg(a[0], HD_SOCKET), a[1]); }

// receive_text S N Text: N bytes; fewer only at the end
extern "C" int32_t doxa_net_receive(doxaTerm **a) {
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
  if (ok && s.find('\0') != std::string::npos) {
    return ioFail("the text contains a null character");
  }
  return ok && doxa_unify(a[2], stringTerm(s));
}

extern "C" int32_t doxa_net_close(doxaTerm **a) {
  doxaTerm *t = deref(a[0]);
  closeConn(connArg(t, t->tag == T_HANDLE && t->ctor == HD_LISTENER ? HD_LISTENER : HD_SOCKET));
  return 1;
}

// A term on a connection: its length in decimal, a newline, and its encoding
extern "C" int32_t doxa_net_send_term(doxaTerm **a) {
  std::string s = encodeTerm(a[1]);
  if (s.size() > MaxMessage) {
    doxa_fatal("send_term: the term is too large");
  }
  return sendAll(connArg(a[0], HD_SOCKET), std::to_string(s.size()) + "\n" + s);
}

extern "C" int32_t doxa_net_receive_term(doxaTerm **a) {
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
  doxaTerm *t = decodeTerm(s, strArg(a[2]).c_str(), error);
  return t ? doxa_unify(a[1], t) : ioFail("receive_term: " + error);
}

extern "C" int32_t doxa_encode_term(doxaTerm **a) { return doxa_unify(a[1], stringTerm(encodeTerm(a[0]))); }
extern "C" int32_t doxa_decode_term(doxaTerm **a) {
  std::string error;
  doxaTerm *t = decodeTerm(strArg(a[0]), strArg(a[2]).c_str(), error);
  return t ? doxa_unify(a[1], t) : ioFail("decode_term: " + error);
}
