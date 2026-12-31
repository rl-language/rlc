# REQUIRES: has_ruby
# RUN: split-file %s %t
# RUN: rlc %t/source.rl -o %t/lib%sharedext -i %stdlib --shared
# RUN: rlc %t/source.rl -o %t/library.rb -i %stdlib --ruby
# RUN: ruby %t/to_run.rb

#--- source.rl
@classes
act play() -> Game:
    actions:
        act stop()
        act wait()

# an alternative of classes that have no fields
fun waiting() -> AnyGameAction:
    let result : AnyGameAction
    let wait : GameWait
    result = wait
    return result

#--- to_run.rb
require_relative 'library'

waiting = RLC::waiting
raise "wrong active member" unless waiting[0].nil?
raise "wrong active member" if waiting[1].nil?
