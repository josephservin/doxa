// TLS with the OpenSSL library of the system, which is loaded when a program
// first needs it: the others do not depend on it. Certificates are always
// checked, and TLS 1.2 is the oldest version.
#include "tls.h"

#include <algorithm>
#include <arpa/inet.h>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <mutex>

// The constants of <openssl/ssl.h> that are used here
enum {
  FILETYPE_PEM = 1,
  ERROR_SSL = 1,
  ERROR_WANT_READ = 2,
  ERROR_WANT_WRITE = 3,
  ERROR_SYSCALL = 5,
  ERROR_ZERO_RETURN = 6,
  VERIFY_PEER = 1,
  CTRL_MODE = 33,
  CTRL_SET_TLSEXT_HOSTNAME = 55,
  CTRL_SET_MIN_PROTO_VERSION = 123,
  MODE_ENABLE_PARTIAL_WRITE = 1,
  MODE_ACCEPT_MOVING_WRITE_BUFFER = 2,
  TLS1_2_VERSION = 0x0303,
};

#define FUNCTIONS(F)                                                                                                   \
  F(const void *, TLS_client_method, (void))                                                                           \
  F(const void *, TLS_server_method, (void))                                                                           \
  F(void *, SSL_CTX_new, (const void *))                                                                               \
  F(void, SSL_CTX_free, (void *))                                                                                      \
  F(int, SSL_CTX_up_ref, (void *))                                                                                     \
  F(long, SSL_CTX_ctrl, (void *, int, long, void *))                                                                   \
  F(void, SSL_CTX_set_verify, (void *, int, void *))                                                                   \
  F(int, SSL_CTX_set_default_verify_paths, (void *))                                                                   \
  F(int, SSL_CTX_load_verify_locations, (void *, const char *, const char *))                                          \
  F(int, SSL_CTX_use_certificate_chain_file, (void *, const char *))                                                   \
  F(int, SSL_CTX_use_PrivateKey_file, (void *, const char *, int))                                                     \
  F(int, SSL_CTX_check_private_key, (const void *))                                                                    \
  F(void *, SSL_new, (void *))                                                                                         \
  F(void, SSL_free, (void *))                                                                                          \
  F(int, SSL_set_fd, (void *, int))                                                                                    \
  F(long, SSL_ctrl, (void *, int, long, void *))                                                                       \
  F(int, SSL_set1_host, (void *, const char *))                                                                        \
  F(void *, SSL_get0_param, (void *))                                                                                  \
  F(void, SSL_set_connect_state, (void *))                                                                             \
  F(void, SSL_set_accept_state, (void *))                                                                              \
  F(int, SSL_do_handshake, (void *))                                                                                   \
  F(int, SSL_read, (void *, void *, int))                                                                              \
  F(int, SSL_write, (void *, const void *, int))                                                                       \
  F(int, SSL_shutdown, (void *))                                                                                       \
  F(int, SSL_get_error, (const void *, int))                                                                           \
  F(long, SSL_get_verify_result, (const void *))                                                                       \
  F(int, X509_VERIFY_PARAM_set1_ip_asc, (void *, const char *))                                                        \
  F(const char *, X509_verify_cert_error_string, (long))                                                               \
  F(unsigned long, ERR_get_error, (void))                                                                              \
  F(const char *, ERR_reason_error_string, (unsigned long))                                                            \
  F(void, ERR_clear_error, (void))

#define DECLARE(R, N, A) static R(*N) A;
FUNCTIONS(DECLARE)
#undef DECLARE

static bool load(std::string &error) {
  static std::mutex Mu;
  static int State = 0; // 1: loaded, -1: cannot be
  static std::string Problem;
  std::lock_guard<std::mutex> L(Mu);
  if (!State) {
    State = -1;
    // Not plain libssl.dylib: macOS has one that stops the program
    static const char *const Names[] = {
#ifdef __APPLE__
        "/opt/homebrew/opt/openssl@3/lib/libssl.3.dylib", "/usr/local/opt/openssl@3/lib/libssl.3.dylib",
        "/opt/local/lib/libssl.3.dylib", "libssl.3.dylib",
#else
        "libssl.so.3", "libssl.so.1.1",
#endif
    };
    const char *Own = getenv("EDOXA_LIBSSL");
    void *H = Own ? dlopen(Own, RTLD_NOW | RTLD_LOCAL) : nullptr;
    for (size_t i = 0; !Own && !H && i < sizeof Names / sizeof *Names; ++i) {
      H = dlopen(Names[i], RTLD_NOW | RTLD_LOCAL);
    }
    if (!H) {
      Problem = "cannot load the OpenSSL library (version 3), which encrypted connections need; EDOXA_LIBSSL can "
                "give the file name of libssl";
    } else {
      State = 1;
#define LOOKUP(R, N, A)                                                                                                \
  if (!(N = (R(*) A)dlsym(H, #N))) {                                                                                   \
    State = -1;                                                                                                        \
    Problem = "the OpenSSL library has no " #N;                                                                        \
  }
      FUNCTIONS(LOOKUP)
#undef LOOKUP
    }
  }
  error = Problem;
  return State == 1;
}

// The first error that the library has noted on this thread
static std::string reason(const std::string &otherwise) {
  unsigned long e = ERR_get_error();
  const char *s = e ? ERR_reason_error_string(e) : nullptr;
  ERR_clear_error();
  return s ? s : otherwise;
}

static TlsContext *newContext(const void *method, std::string &error) {
  ERR_clear_error();
  void *C = SSL_CTX_new(method);
  if (!C || SSL_CTX_ctrl(C, CTRL_SET_MIN_PROTO_VERSION, TLS1_2_VERSION, nullptr) != 1) {
    error = reason("cannot create a TLS context");
    if (C) {
      SSL_CTX_free(C);
    }
    return nullptr;
  }
  SSL_CTX_ctrl(C, CTRL_MODE, MODE_ENABLE_PARTIAL_WRITE | MODE_ACCEPT_MOVING_WRITE_BUFFER, nullptr);
  return (TlsContext *)C;
}

TlsContext *tlsClientContext(const std::string &trusted, std::string &error) {
  if (!load(error)) {
    return nullptr;
  }
  static std::mutex Mu;
  static TlsContext *System = nullptr; // reading its many certificates takes a while
  std::lock_guard<std::mutex> L(Mu);
  if (trusted.empty() && System) {
    SSL_CTX_up_ref(System);
    return System;
  }
  TlsContext *C = newContext(TLS_client_method(), error);
  if (!C) {
    return nullptr;
  }
  SSL_CTX_set_verify(C, VERIFY_PEER, nullptr);
  int ok = trusted.empty() ? SSL_CTX_set_default_verify_paths(C)
                           : SSL_CTX_load_verify_locations(C, trusted.c_str(), nullptr);
  if (ok != 1) {
    error = "cannot load the trusted certificates " + trusted + ": " + reason("not valid");
    SSL_CTX_free(C);
    return nullptr;
  }
  if (trusted.empty()) {
    SSL_CTX_up_ref(C);
    System = C;
  }
  return C;
}

TlsContext *tlsServerContext(const std::string &certificate, const std::string &key, std::string &error) {
  if (!load(error)) {
    return nullptr;
  }
  TlsContext *C = newContext(TLS_server_method(), error);
  if (!C) {
    return nullptr;
  }
  if (SSL_CTX_use_certificate_chain_file(C, certificate.c_str()) != 1) {
    error = "the certificate " + certificate + ": " + reason("not valid");
  } else if (SSL_CTX_use_PrivateKey_file(C, key.c_str(), FILETYPE_PEM) != 1 || SSL_CTX_check_private_key(C) != 1) {
    error = "the key " + key + ": " + reason("not valid");
  } else {
    return C;
  }
  SSL_CTX_free(C);
  return nullptr;
}

void tlsFreeContext(TlsContext *C) { SSL_CTX_free(C); }

static Tls *newTls(TlsContext *C, int fd, std::string &error) {
  ERR_clear_error();
  void *S = SSL_new(C);
  if (S && SSL_set_fd(S, fd) == 1) {
    return (Tls *)S;
  }
  error = reason("cannot create a TLS connection");
  if (S) {
    SSL_free(S);
  }
  return nullptr;
}

Tls *tlsConnect(TlsContext *C, int fd, const std::string &host, std::string &error) {
  Tls *T = newTls(C, fd, error);
  if (!T) {
    return nullptr;
  }
  // The certificate must be for this host: an address, or a name, which is
  // also sent, since a server may have several
  unsigned char address[sizeof(in6_addr)];
  bool isAddress = inet_pton(AF_INET, host.c_str(), address) == 1 || inet_pton(AF_INET6, host.c_str(), address) == 1;
  bool ok = isAddress ? X509_VERIFY_PARAM_set1_ip_asc(SSL_get0_param(T), host.c_str()) == 1
                      : !host.empty() && SSL_set1_host(T, host.c_str()) == 1 &&
                            SSL_ctrl(T, CTRL_SET_TLSEXT_HOSTNAME, 0, (void *)host.c_str()) == 1;
  if (!ok) {
    error = reason("not a host name");
    SSL_free(T);
    return nullptr;
  }
  SSL_set_connect_state(T);
  return T;
}

Tls *tlsAccept(TlsContext *C, int fd, std::string &error) {
  Tls *T = newTls(C, fd, error);
  if (T) {
    SSL_set_accept_state(T);
  }
  return T;
}

void tlsClose(Tls *T) {
  ERR_clear_error();
  SSL_shutdown(T); // tell the other side, if the connection is in order
  ERR_clear_error();
  SSL_free(T);
}

// r: the result of a call on T
static TlsWant outcome(Tls *T, int r, int e, std::string &error) {
  switch (SSL_get_error(T, r)) {
  case ERROR_WANT_READ:
    return TlsWant::Read;
  case ERROR_WANT_WRITE:
    return TlsWant::Write;
  case ERROR_ZERO_RETURN:
    return TlsWant::End;
  case ERROR_SYSCALL:
    error = e ? strerror(e) : "the connection was cut off";
    break;
  default:
    if (long v = SSL_get_verify_result(T)) {
      error = std::string("the certificate is not trusted: ") + X509_verify_cert_error_string(v);
    } else {
      error = reason("TLS error");
      if (error == "unexpected eof while reading") {
        error = "the connection was cut off";
      }
    }
  }
  ERR_clear_error();
  return TlsWant::Error;
}

TlsWant tlsHandshake(Tls *T, std::string &error) {
  ERR_clear_error();
  errno = 0;
  int r = SSL_do_handshake(T);
  return r == 1 ? TlsWant::Nothing : outcome(T, r, errno, error);
}

TlsWant tlsRead(Tls *T, char *buf, size_t size, size_t &done, std::string &error) {
  ERR_clear_error();
  errno = 0;
  int r = SSL_read(T, buf, (int)size);
  done = r > 0 ? (size_t)r : 0;
  return r > 0 ? TlsWant::Nothing : outcome(T, r, errno, error);
}

TlsWant tlsWrite(Tls *T, const char *buf, size_t size, size_t &done, std::string &error) {
  ERR_clear_error();
  errno = 0;
  int r = SSL_write(T, buf, (int)std::min(size, (size_t)65536));
  done = r > 0 ? (size_t)r : 0;
  return r > 0 ? TlsWant::Nothing : outcome(T, r, errno, error);
}
