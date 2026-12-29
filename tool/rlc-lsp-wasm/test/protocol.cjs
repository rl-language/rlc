// Runs rlc-lsp for WebAssembly in node and checks its answers.
//   node protocol.cjs rlc-lsp.js
const assert = require('node:assert/strict');
const path = require('node:path');
const rlcLsp = require(path.resolve(process.argv[2]));

const program = `import game
import collections.vector

cls Circle:
    Int radius

fun main() -> Int:
    let c : Circle
    let v : Vector<Int>
    let s = side()
    c.radius = 3
    return missing
`;
const uri = 'file:///project/program.rl';

(async () => {
    const received = [];
    const logged = [];
    const lsp = await rlcLsp({
        onMessage: (text) => received.push(JSON.parse(text)),
        printErr: (line) => logged.push(line),
    });
    const send = (message) => {
        received.length = 0;
        lsp.send(JSON.stringify({ jsonrpc: '2.0', ...message }));
        return received.slice();
    };
    const ask = (id, method, params) => {
        const answers = send({ id, method, params });
        assert.equal(answers.length, 1);
        assert.equal(answers[0].id, id);
        return answers[0].result;
    };

    // a module that is only in the virtual file system
    lsp.FS.mkdirTree('/library');
    lsp.FS.writeFile('/library/game.rl', 'fun side() -> Int:\n    return 1\n');
    lsp.addInclude('/library');

    assert.ok(ask(0, 'initialize', { processId: 1, capabilities: {} }).capabilities.definitionProvider);

    // both the module above and the embedded standard library are found
    const errorsOf = (answers) => {
        assert.equal(answers.length, 1);
        assert.equal(answers[0].method, 'textDocument/publishDiagnostics');
        return answers[0].params.diagnostics.map((diagnostic) => diagnostic.message);
    };
    const open = { uri, languageId: 'rulebook', version: 1, text: program };
    assert.deepEqual(errorsOf(send({ method: 'textDocument/didOpen', params: { textDocument: open } })),
        ['No known value missing']);

    // the state is kept from one message to the next
    const change = (version, text) => send({
        method: 'textDocument/didChange',
        params: { textDocument: { uri, version }, contentChanges: [{ text }] },
    });
    const fixed = program.replace('missing', 'c.radius + s');
    assert.deepEqual(errorsOf(change(2, fixed)), []);

    const position = { line: fixed.split('\n').indexOf('    c.radius = 3'), character: 6 };
    const names = ask(1, 'textDocument/completion', { textDocument: { uri }, position });
    assert.ok(names.items.some((item) => item.label === 'radius'));

    const [definition] = ask(2, 'textDocument/definition', {
        textDocument: { uri }, position: { line: position.line, character: 4 },
    });
    assert.equal(definition.uri, uri);

    // characters that are longer than a byte
    assert.deepEqual(errorsOf(change(3, `# é → 🎲\n${fixed}`)), []);

    assert.deepEqual(logged, []);
    // a message that cannot be read is logged, and the next ones are answered
    lsp.send('{');
    assert.equal(logged.length, 1);
    assert.equal(ask(3, 'shutdown'), null);
})().catch((error) => {
    console.error(error);
    process.exit(1);
});
