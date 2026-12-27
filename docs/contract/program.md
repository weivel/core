# `program`

A host program in the language: it runs any library serving the standard's `weivel.host` (`host.h`), from a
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
- The command line's process ends within a bounded time, however its run was asked to end or came to its end: a clock
  independent of every thread a plugin can hold counts from the stop request, during an activation and an action too, or
  from the moment the run left its plan, and goes on past `stop` until the process is gone. The bound is one number,
  `--end-within <milliseconds>` before the host library, from 1 to 2147483647 and 15000 by default, the same in every
  language; a program whose actions run on for long after a request passes a longer one. No word that begins with `--`
  is taken for the host library, so `--end-within=<milliseconds>` is refused and runs nothing. At the bound the program
  says on standard error what has not ended: the plugin being activated or released, the action, the imports that have
  not been connected or have not settled, the calls other programs made into this one, or the closing of the calls
  between programs. It then writes out what its streams hold and ends the process, with the run's code when `stop`
  answered by then and a failing one when it had not.
  That line and those streams are given a second, which no language lengthens: the process ends as soon as they are
  written, or when the second is over, so the line may be missing where nobody reads, where the machine gives the
  process no turn, or where whoever started the program handed it a pipe that is full and set not to wait
  (non-blocking). A run embedded in another program's process never ends that process.
- A stop request that arrives once the run has ended, while something still holds the process, ends it at once in the
  same way. A further request before that changes nothing.
- On Windows two hangs of a library are out of reach. Once `main` returned, the system ends every other thread, the
  clock's too, before it tells the libraries still loaded, so one that hangs there keeps the process. And one that hangs
  as it is loaded or unloaded holds the loader's lock, which the thread that would hear a terminate signal waits for:
  the signal goes unheard, though a clock that counts already still ends the process.
- Every language ships it, and the kit's `host/` layer vectors bind each one.
- It may not decide an order, a mode, an exit code or a plugin's services of its own.
