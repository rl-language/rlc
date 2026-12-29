// The functions of the object that rlcLsp() gives, see building.md.

// Sends a message of the protocol, a string with a JSON object. The answers
// have been given to onMessage when it returns.
Module['send'] = (message) => Module['ccall']('rlc_lsp_send', null, ['string'], [message]);

// Adds a directory of FS to those where imports are searched.
Module['addInclude'] = (directory) => Module['ccall']('rlc_lsp_add_include', null, ['string'], [directory]);
