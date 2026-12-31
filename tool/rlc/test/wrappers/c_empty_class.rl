# RUN: split-file %s %t
# RUN: rlc %t/source.rl -o %t/lib%libext -i %stdlib --compile
# RUN: rlc %t/source.rl -o %t/header.h -i %stdlib --header
# RUN: clang %t/to_run.c %t/lib%libext -o %t/result%exeext
# RUN: %t/result%exeext
# RUN: rlc %t/source.rl -o %t/header.h -i %stdlib --new-header
# RUN: clang %t/to_run.c %t/lib%libext -o %t/result_new%exeext
# RUN: %t/result_new%exeext

#--- source.rl
@classes
act play() -> Game:
    actions:
        act stop()
        act wait()

#--- to_run.c
#include <stdint.h>
#include <stdbool.h>
#define RLC_GET_FUNCTION_DECLS
#define RLC_GET_TYPE_DECLS
#define RLC_GET_TYPE_DEFS
#include "./header.h"

int main() {
    if (sizeof(GameWait) != 1 || sizeof(struct AnyGameAction) != 16)
        return 1;
    struct AnyGameAction waiting;
    GameWait wait;
    rl_m_init__AnyGameAction(&waiting);
    rl_m_init__GameWait(&wait);
    rl_m_assign__AnyGameAction_GameWait(&waiting, &wait);
    return waiting.active_index != 1;
}
