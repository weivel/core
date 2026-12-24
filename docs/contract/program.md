# `program`

A host program in the language: it runs any C library serving the standard's `weivel.host` (`host.h`), from a
command line and as a function, and gives each plugin what the standard's `weivel.scope` answers for it.

- It carries out `host.h` and nothing more: every decision of a run is the host library's answer, and the program
  reads the clock and passes it in.
- It stands on the host and the standard: it loads libraries and plugins through the host's public surface and
  parses every file through the standard.
- It asks `weivel_supports` for every plugin of the plan, once that plugin's scope is open and before it is activated,
  offering the contract of its own language (`weivel.<language>`), every service of the libraries it loaded, every
  service that scope answers and every service another plugin of the plan provides by its manifest, each at its
  revision. So it reads every manifest before the first activation, and leaves out a plugin already refused or failed.
  That is everything the run has, so the offers are `complete`: its activation plan is drawn from capabilities and
  would refuse no plugin for a service it needs. A plugin the core refuses is told as REFUSED with the core's detail and
  is never activated, and a service withheld for an earlier revision is a line in the log.
- Every language ships it, and the kit's `host/` layer vectors bind each one.
- It may not decide an order, a mode, an exit code or a plugin's services of its own.
