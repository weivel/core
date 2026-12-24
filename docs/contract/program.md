# `program`

A host program in the language: it runs any C library serving the standard's `weivel.host` (`host.h`), from a
command line and as a function, and gives each plugin what the standard's `weivel.scope` answers for it.

- It carries out `host.h` and nothing more: every decision of a run is the host library's answer, and the program
  reads the clock and passes it in.
- It stands on the host and the standard: it loads libraries and plugins through the host's public surface and
  parses every file through the standard.
- Before the first activation it reads and registers every plugin of the plan and opens each one's scope, in the
  plan's order. A plugin whose manifest provides an id outside its own namespace is refused there and counts for
  nobody. A scope that answers a service under an id the manifest of another plugin provides refuses its plugin.
- Then, at each plugin's turn and before it is activated, it asks `weivel_supports`, offering the contract of its own
  language (`weivel.<language>`), every service of the libraries it loaded that is not declared `hostOnly`, and every
  service that plugin's scope answers, each at its revision, and as `others` every other plugin of the plan that is
  activated or still to come, with what that one is offered itself. That is everything the run has, so the offers are
  `complete`: its activation plan is drawn from capabilities and would refuse no plugin for a service it needs. The
  core alone judges which of the others will bring what they provide, so the plan's order decides nothing about it but
  for a plugin whose activation fails: one after it that needs what it provides is refused, one before it runs
  already. A service a plugin provides but does not list in its manifest counts for nobody. A plugin the core refuses
  is told as REFUSED with the core's detail and is never activated, and a service withheld for an earlier revision is
  a line in the log.
- Every language ships it, and the kit's `host/` layer vectors bind each one.
- It may not decide an order, a mode, an exit code or a plugin's services of its own.
