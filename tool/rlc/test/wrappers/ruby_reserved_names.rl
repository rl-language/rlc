# REQUIRES: has_ruby
# RUN: split-file %s %t
# RUN: rlc %t/source.rl -o %t/lib%sharedext -i %stdlib --shared
# RUN: rlc %t/source.rl -o %t/library.rb -i %stdlib --ruby
# RUN: ruby %t/to_run.rb

# Keywords of Ruby can be methods, but not parameters or classes. A class
# starts with a capital letter, and `class` would replace a method of Ruby.

#--- source.rl
cls module:
    Int end
    Int class

    fun rescue(Int nil, Int X) -> Int:
        return self.end + self.class + nil - X

enum Kind:
    begin
    class

fun unless(Int when) -> Int {when > 0}:
    return when + 1

fun kind_value(Kind kind) -> Int:
    return kind.value

act play() -> Game:
    frm until = 0
    act yield(Int def)
    until = def

#--- to_run.rb
require_relative 'library'

value = RLC::Module.new
value.end = 5
value.class_ = 6
raise "method" unless value.rescue(3, 1) == 13
raise "class" unless value.class == RLC::Module
raise "enum" unless RLC::kind_value(RLC::Kind.begin) == 0
raise "enum" unless RLC::kind_value(RLC::Kind.class_) == 1
raise "function" unless RLC::unless(4) == 5
game = RLC::play
game.yield(4)
raise "action" unless game.until == 4
