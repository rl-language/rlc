# RUN: rlc %s -o %t -i %stdlib
# RUN: %t%exeext
# UNSUPPORTED: interpret

act child() -> Child:
  while true:
    act first()
    act second()

act parent() -> Parent:
  frm task = child()
  while true:
    subaction task

fun main() -> Int:
  let p = parent()
  if !can p.first() or can p.second():
    return 1
  p.first()
  if can p.first() or !can p.second():
    return 2
  p.second()
  if !can p.first() or can p.second():
    return 3
  return 0
