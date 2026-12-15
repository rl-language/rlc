# RUN: rlc %s -o %t -i %stdlib
# RUN: %t%exeext | FileCheck %s

import action

act first() -> First:
  # Only the first group owns a value that needs a destructor.
  act open(String path)
  act close()

act second() -> Second:
  act skip()

@classes
act either() -> Either:
  frm a = first()
  frm b = second()
  subaction* a, b

using Child = First | Second

@classes
act selected(frm Child child) -> Selected:
  subaction* child

@classes
act single() -> Single:
  act stop()

fun<T> show(T groups):
  for group of groups:
    print("group")
    for name, action of group:
      print(name)

fun main() -> Int:
  # A simultaneous wait shares one group across both frames.
  # CHECK: group
  # CHECK-NEXT: EitherOpen
  # CHECK-NEXT: EitherClose
  # CHECK-NEXT: EitherSkip
  let both : ResumptionEitherAction
  show(both)

  # An alternative-typed wait reserves separate groups for each branch.
  # CHECK-NEXT: group
  # CHECK-NEXT: SelectedOpen
  # CHECK-NEXT: group
  # CHECK-NEXT: SelectedClose
  # CHECK-NEXT: group
  # CHECK-NEXT: SelectedSkip
  let branch : ResumptionSelectedAction
  show(branch)

  # Both levels must survive even when they each have just one member.
  # CHECK-NEXT: group
  # CHECK-NEXT: SingleStop
  let single_group : ResumptionSingleAction
  show(single_group)
  return 0
