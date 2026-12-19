# RUN: rlc %s -o %t -i %stdlib --emit-bound-checks
# RUN: not --crash %t%exeext
# UNSUPPORTED: interpret

act child() -> Child:
  act first()
  act second()

act parent(frm Int index) -> Parent:
  frm tasks : Child[2]
  subaction tasks[index]

fun main() -> Int:
  # Check the receiver access during suspension, before can() or dispatch.
  let s = parent(2)
  return int(s.is_done())
