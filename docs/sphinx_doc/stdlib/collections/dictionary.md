# dictionary.rl

## Class Entry

### Fields
- `Bool occupied`
- `Int hash`
- `KeyType key`
- `ValueType value`

## Class Dict

```text
 every entry of _entries is constructed, including those that are not
 occupied, so all of them can be assigned and destroyed
```

### Methods
- **Function**: `init()`
- **Function**: `insert(KeyType key, ValueType value) -> Bool`
- **Function**: `get(KeyType key) -> ValueType`
- **Function**: `contains(KeyType key) -> Bool`
- **Function**: `remove(KeyType key) -> Bool`
- **Function**: `keys() -> Vector<KeyType>`
- **Function**: `values() -> Vector<ValueType>`
- **Function**: `empty() -> Bool`

```text
 returns true if the
 size of the dictionary is equal
 to zero
```

- **Function**: `size() -> Int`

```text
 returns true if the
 size of the dictionary is equal
 to zero
```

- **Function**: `clear()`

```text
 erases all the elements
 of the dictionary
```

- **Function**: `drop()`
