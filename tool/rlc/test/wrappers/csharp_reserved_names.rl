# RUN: split-file %s %t
# RUN: rlc %t/source.rl -o %t/Lib%sharedext -i %stdlib --shared
# RUN: rlc %t/source.rl -o %t/csharp.cs -i %stdlib --c-sharp
# RUN: mcs -out:%t/executable.exe %t/csharp.cs %t/main.cs -unsafe
# RUN: mono %t/executable.exe
# REQUIRES: has_mono

# C# writes a name that is a keyword after a @.

#--- source.rl
cls lock:
    Int params
    Int out

    fun checked(Int base, Int event) -> Int:
        return self.params + self.out + base - event

enum Kind:
    null
    string

fun fixed(Int object, Int out) -> Int:
    return object - out

fun make() -> lock | Kind:
    let made : lock
    made.params = 3
    let result : lock | Kind
    result = made
    return result

act play() -> Game:
    frm short = 0
    act goto(Int long)
    short = long

#--- main.cs
using System;
using System.IO;
using System.Reflection;
class Tester {
    public static int Main() {
        RLCNative.setup(Path.GetDirectoryName(Assembly.GetEntryAssembly().Location) + "/Lib" + RLCNative.SharedLibExtension);
        var value = new @lock();
        value.@params = 5;
        value.@out = 6;
        if (value.@checked(3, 1) != 13) return 1;
        if (Kind.@string().value != 1) return 2;
        if (RLC.@fixed(4, 1) != 3) return 3;
        if (RLC.make().get_lock.@params != 3) return 4;
        var game = RLC.play();
        game.@goto(4);
        return game.@short == 4 ? 0 : 5;
    }
}
