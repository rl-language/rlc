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

# Values that players and networks do not see.

import collections.vector
import serialization.to_byte_vector
import string

# A value that machine learning does not observe, whoever the player is. The
# deck of a card game is one: no player knows its order.
cls<T> Hidden:
    T value

    # Changes the value.
    fun assign(T content):
        self.value = content

# Writes the value. It is hidden only from observations.
fun<T> append_to_vector(Hidden<T> to_add, Vector<Byte> output):
    append_to_byte_vector(to_add.value, output)

fun<T> max_byte_size(Hidden<T> obj) -> Int:
    return max_byte_size_of(obj.value)

# Reads the value.
fun<T> parse_from_vector(Hidden<T> to_add, Vector<Byte> output, Int index) -> Bool:
    return from_byte_vector(to_add.value, output, index)

# Writes the value. It is hidden only from observations.
fun<T> append_to_string(Hidden<T> to_add, String output):
    to_string(to_add.value, output)

# Reads the value.
fun<T> parse_string(Hidden<T> to_add, String input, Int index) -> Bool:
    return from_string(to_add.value, input, index) 


# A value that only the player `owner` observes, as the cards in a hand, or
# that everyone does if `owner` is -1.
cls<T> HiddenInformation:
    T value 
    Int owner

    # Changes the value.
    fun assign(T content):
        self.value = content

    # Whether every player observes the value.
    fun is_visible_to_all() -> Bool:
        return self.owner == -1

    # Shows the value to every player.
    fun set_visible_by_all():
        self.owner = -1

    # Shows the value only to a player.
    fun set_visible_by_player(Int player_id):
        self.owner = player_id
