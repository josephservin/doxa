// Encrypted connections (TLS), as net.cpp uses them
#ifndef EDOXART_TLS_H
#define EDOXART_TLS_H

#include <cstddef>
#include <string>

struct Tls;        // one connection
struct TlsContext; // certificates, for any number of them

// What a call that cannot go on waits for; Nothing: it is done
enum class TlsWant { Nothing, Read, Write, End, Closed, Error };

// null: an error. The contexts are freed with tlsFreeContext.
TlsContext *tlsClientContext(const std::string &trusted, std::string &error); // "": what the system trusts
TlsContext *tlsServerContext(const std::string &certificate, const std::string &key, std::string &error);
void tlsFreeContext(TlsContext *C);

// fd does not block. null: an error
Tls *tlsConnect(TlsContext *C, int fd, const std::string &host, std::string &error);
Tls *tlsAccept(TlsContext *C, int fd, std::string &error);
void tlsClose(Tls *T); // also frees it; fd stays open

// None of these waits. One at a time for a connection.
TlsWant tlsHandshake(Tls *T, std::string &error); // tlsRead and tlsWrite do it as well
TlsWant tlsRead(Tls *T, char *buf, size_t size, size_t &done, std::string &error);
TlsWant tlsWrite(Tls *T, const char *buf, size_t size, size_t &done, std::string &error);

#endif
