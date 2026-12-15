#
#Copyright 2024 Massimo Fioravanti
#
#Licensed under the Apache License, Version 2.0 (the "License");
#you may not use this file except in compliance with the License.
#You may obtain a copy of the License at
#
#   http://www.apache.org/licenses/LICENSE-2.0
#
#Unless required by applicable law or agreed to in writing, software
#distributed under the License is distributed on an "AS IS" BASIS,
#WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
#See the License for the specific language governing permissions and
#limitations under the License.
#

import action

fun gen_printer_parser():
    let state : Game
    let any_action :  AnyGameAction
    gen_python_methods(state, any_action)
    let groups : ResumptionGameAction
    let tables = policy_action_tables(groups, any_action)
    if tables.size() > 0:
        tables.get(0)

# Keep the existing action representation for apply, masks and replay.
# Each inner alternative enumerates only the choices at one resumption.
fun<Group, Any> _policy_actions(Group group, Any variant) -> Vector<Any>:
    let result : Vector<Any>
    for field of group:
        using Action = type(field)
        let action : Action
        let values = enumerate(action)
        for value in values:
            let choice : Any
            choice = value
            result.append(choice)
    return result

fun<Groups, Any> policy_action_tables(Groups groups, Any variant) -> Vector<Vector<Any>>:
    let tables : Vector<Vector<Any>>
    for group of groups:
        tables.append(_policy_actions(group, variant))
    return tables
