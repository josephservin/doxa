# Earthquake HQ

A headquarters for the earthquake case study: it runs the compiled
`earthquake.doxa` with `EARTHQUAKE_TRACE` set and replays its three missions in
the browser: the messages between the coordinator, the crews and the authority;
the plan; the goals; the norms with their deadlines; who believes what; and the
sanctions.

```sh
go run .                      # http://127.0.0.1:8090 ; -addr, -dir, -doxac to change
go test ./...                 # the trace parser
npm install && npm run css    # only to change the styles (Tailwind v4)
```

It needs the Doxa compiler (`make -C ../../../doxac`). The built CSS,
`static/app.css`, is kept in the repository, so Go alone builds the server.

See §10 of [../__earthquake_case.md](../__earthquake_case.md).
