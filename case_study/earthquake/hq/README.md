# Earthquake HQ

A headquarters for the earthquake case study: it runs the compiled
`earthquake.edoxa` with `EARTHQUAKE_TRACE` set and shows its three missions in
the browser, replayed or live as the program runs (Server-Sent Events): a
timeline of the disaster, every message between the coordinator, the crews and
the authority; the plan; the goals; the norms with their deadlines; who believes
what; and the sanctions.

```sh
go run .                      # http://127.0.0.1:8090 ; -addr, -dir, -edoxac to change
                              # http://127.0.0.1:8090/#live=400 watches a run live
go test ./...                 # the traces, the questions of the page, the map
npm install && npm run css    # only to change the styles (Tailwind v4)
```

**The missions of 2017** are on a page of their own,
http://127.0.0.1:8090/field.html: headquarters and two teams on the data of the
earthquake in Puebla and Morelos. One chooses which road or hospital closes (or
is only said to have closed), when, and how the radio is; the server runs
`field2017.edoxa` or `rumour2017.edoxa` with `FIELD_TRACE` set (10 to 25 seconds;
a run asked for again comes from memory), and the page compares the runs and
replays one on a map, by the clock. What closes, and the rumours, are invented.

It needs the Edoxa compiler (`make -C ../../../edoxac`). The built CSS,
`static/app.css`, is kept in the repository, so Go alone builds the server.

See §10 of [../__earthquake_case.md](../__earthquake_case.md).
