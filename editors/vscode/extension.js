const { spawn } = require('child_process')
const fs = require('fs')
const path = require('path')
const vscode = require('vscode')

// Far more than the one line of a header that lerta lsp writes.
const MAX_HEADER_LENGTH = 1024

// A client of `lerta lsp` (see docs/reference/compiler.md#lsp), written without the
// vscode-languageclient package, so that the extension needs no install of its own: it sends the
// Lerta documents' texts, shows the diagnostics that the server publishes, formats a document by
// its edits, and asks the server for the types of a name, where it is declared, where it is
// referred to, and what may be written where a name is being written. One server runs
// for each lerta command, as each workspace folder may have its own.
// A server that fails is started again only when a document is opened, not at each edit.
function activate(context) {
  const diagnostics = vscode.languages.createDiagnosticCollection('lerta')
  // The servers by their commands, and the server that each open document was sent to, by URI.
  const servers = new Map()
  const holders = new Map()

  // Only the documents of files: a program's modules are files, and the server reads no others. A
  // package's manifest goes to the server too, which reads it as the text being written, though it
  // checks no program of it; other llit files are none of its.
  const isManifest = document =>
    document.languageId === 'llit' && path.basename(document.uri.fsPath) === 'package.llit'
  const isLerta = document =>
    vscode.workspace.isTrusted && (document.languageId === 'lerta' || isManifest(document)) &&
    document.uri.scheme === 'file'

  function start(command) {
    const child = spawn(command, ['lsp'], { stdio: ['pipe', 'pipe', 'pipe'] })
    const server = { command, child, nextId: 1, pending: new Map(), published: new Set(), ended: false }
    servers.set(command, server)
    let buffer = Buffer.alloc(0)
    let stderr = ''
    // A server that writes what is not LSP is taken to be a program that `lerta.path` wrongly names,
    // and ended, as is one whose header goes on past any that lerta lsp writes.
    child.stdout.on('data', data => {
      if (server.ended) return
      buffer = Buffer.concat([buffer, data])
      for (;;) {
        const headerEnd = buffer.indexOf('\r\n\r\n')
        if (headerEnd < 0 && buffer.length <= MAX_HEADER_LENGTH) return
        const header = headerEnd < 0 ? '' : buffer.subarray(0, headerEnd).toString()
        const match = /^Content-Length: *(\d+)\r?$/im.exec(header)
        if (!match) return fail(server, 'lerta lsp wrote a message without its Content-Length')
        const start = headerEnd + 4
        const bodyEnd = start + Number(match[1])
        if (buffer.length < bodyEnd) return
        const body = buffer.subarray(start, bodyEnd).toString()
        buffer = buffer.subarray(bodyEnd)
        try {
          receive(server, JSON.parse(body))
        } catch {
          return fail(server, 'lerta lsp wrote a message that is not LSP')
        }
      }
    })
    // Only the end of what the server wrote is kept, for the message when it ends.
    child.stderr.on('data', data => { stderr = (stderr + data).slice(-1000) })
    // A write to a server that has just ended fails; its end is reported as the child ends.
    child.stdin.on('error', () => {})
    child.on('error', error => end(server, `cannot run '${error.path}' (${error.code})`))
    child.on('close', (code, signal) => {
      end(server, `lerta lsp ended (${signal ?? `exit code ${code}`}) ${stderr.trim()}`.trim())
    })
    // Nothing but the initialize request goes before its result comes, as the protocol has it.
    // The folders open when it starts, whose files the server finds references in.
    const folders = vscode.workspace.workspaceFolders ?? []
    const workspaceFolders = folders.map(folder => ({ uri: folder.uri.toString(), name: folder.name }))
    const params = { processId: process.pid, rootUri: null, workspaceFolders, capabilities: {} }
    server.ready = call(server, 'initialize', params).then(() => write(server, { method: 'initialized', params: {} }))
    server.ready.catch(() => {})
    return server
  }

  // A server that ends takes its diagnostics with it, and lets go of the documents sent to it.
  function end(server, message) {
    if (server.ended) return
    server.ended = true
    for (const { reject } of server.pending.values()) reject(new Error(message))
    const othersPublished = uri =>
      [...servers.values()].some(other => other !== server && !other.ended && other.published.has(uri))
    for (const uri of server.published) {
      if (!othersPublished(uri)) diagnostics.delete(vscode.Uri.parse(uri))
    }
    for (const [uri, holder] of holders) if (holder === server) holders.delete(uri)
    if (!server.stopping) {
      vscode.window.showErrorMessage(`Lerta: ${message}. Set lerta.path, or open a file to start it again.`)
    }
  }

  function fail(server, message) {
    end(server, message)
    server.child.kill()
  }

  function write(server, message) {
    if (server.ended) return
    const body = Buffer.from(JSON.stringify({ jsonrpc: '2.0', ...message }))
    server.child.stdin.write(`Content-Length: ${body.length}\r\n\r\n`)
    server.child.stdin.write(body)
  }

  function call(server, method, params) {
    const id = server.nextId++
    write(server, { id, method, params })
    return new Promise((resolve, reject) => server.pending.set(id, { resolve, reject }))
  }

  const notify = (server, method, params) => server.ready.then(() => write(server, { method, params }), () => {})

  const request = (server, method, params) => server.ready.then(() => call(server, method, params))

  function receive(server, message) {
    if (message.method === 'textDocument/publishDiagnostics') {
      const uri = vscode.Uri.parse(message.params.uri)
      const document = vscode.workspace.textDocuments.find(each => each.uri.fsPath === uri.fsPath)
      server.published.add(message.params.uri)
      diagnostics.set(uri, message.params.diagnostics.map(each => toDiagnostic(each, document)))
      return
    }
    const waiting = server.pending.get(message.id)
    if (!waiting) return
    server.pending.delete(message.id)
    if (message.error) waiting.reject(new Error(message.error.message))
    else waiting.resolve(message.result)
  }

  // Sends the document to the server of its command, which is started if there is none or it has
  // ended, and then sent each open document of that command that no other server holds.
  function open(document) {
    if (!isLerta(document) || holders.has(document.uri.toString())) return
    const command = lertaPath(document)
    const running = servers.get(command)
    if (running && !running.ended) return sendOpen(running, document)
    const server = start(command)
    vscode.workspace.textDocuments
      .filter(each => isLerta(each) && lertaPath(each) === command && !holders.has(each.uri.toString()))
      .forEach(each => sendOpen(server, each))
  }

  function sendOpen(server, document) {
    const uri = document.uri.toString()
    holders.set(uri, server)
    const textDocument = { uri, languageId: document.languageId, version: document.version, text: document.getText() }
    notify(server, 'textDocument/didOpen', { textDocument })
  }

  function change(event) {
    const uri = event.document.uri.toString()
    const server = holders.get(uri)
    if (!server) return
    const textDocument = { uri, version: event.document.version }
    notify(server, 'textDocument/didChange', { textDocument, contentChanges: [{ text: event.document.getText() }] })
  }

  function close(document) {
    const uri = document.uri.toString()
    const server = holders.get(uri)
    if (!server) return
    holders.delete(uri)
    notify(server, 'textDocument/didClose', { textDocument: { uri } })
  }

  const formatter = {
    async provideDocumentFormattingEdits(document) {
      const server = holders.get(document.uri.toString())
      if (!server) return []
      const params = { textDocument: { uri: document.uri.toString() }, options: {} }
      const edits = await request(server, 'textDocument/formatting', params).catch(() => null)
      return (edits ?? []).map(edit => vscode.TextEdit.replace(toRange(edit.range), edit.newText))
    },
  }

  // A request about a position in a document, of the server that holds it.
  async function askAt(document, position, method, more = {}) {
    const server = holders.get(document.uri.toString())
    if (!server) return null
    const params = { textDocument: { uri: document.uri.toString() }, position: { line: position.line, character: position.character }, ...more }
    return request(server, method, params).catch(() => null)
  }

  const hovers = {
    async provideHover(document, position) {
      const hover = await askAt(document, position, 'textDocument/hover')
      return hover && new vscode.Hover(new vscode.MarkdownString(hover.contents.value))
    },
  }

  const definitions = {
    async provideDefinition(document, position) {
      const location = await askAt(document, position, 'textDocument/definition')
      return location && new vscode.Location(vscode.Uri.parse(location.uri), toRange(location.range))
    },
  }

  const references = {
    async provideReferences(document, position, { includeDeclaration }) {
      const params = { context: { includeDeclaration } }
      const locations = (await askAt(document, position, 'textDocument/references', params)) ?? []
      return locations.map(location => new vscode.Location(vscode.Uri.parse(location.uri), toRange(location.range)))
    },
  }

  // The server's kinds of items are the LSP's, which VS Code's number one less.
  const completions = {
    async provideCompletionItems(document, position) {
      const items = (await askAt(document, position, 'textDocument/completion')) ?? []
      return items.map(item => {
        const shown = new vscode.CompletionItem(item.label, item.kind - 1)
        shown.detail = item.detail ?? undefined
        return shown
      })
    },
  }

  function stop(server) {
    if (server.ended) return
    server.stopping = true
    request(server, 'shutdown', null)
      .then(() => notify(server, 'exit', null), () => {})
      .finally(() => server.child.stdin.end())
  }

  context.subscriptions.push(
    diagnostics,
    vscode.workspace.onDidOpenTextDocument(open),
    vscode.workspace.onDidChangeTextDocument(change),
    vscode.workspace.onDidCloseTextDocument(close),
    vscode.workspace.onDidGrantWorkspaceTrust(() => vscode.workspace.textDocuments.forEach(open)),
    vscode.languages.registerDocumentFormattingEditProvider({ language: 'lerta', scheme: 'file' }, formatter),
    vscode.languages.registerHoverProvider({ language: 'lerta', scheme: 'file' }, hovers),
    vscode.languages.registerDefinitionProvider({ language: 'lerta', scheme: 'file' }, definitions),
    vscode.languages.registerReferenceProvider({ language: 'lerta', scheme: 'file' }, references),
    vscode.languages.registerCompletionItemProvider({ language: 'lerta', scheme: 'file' }, completions, '.'),
    { dispose: () => servers.forEach(stop) },
  )
  vscode.workspace.textDocuments.forEach(open)
}

function lertaPath(document) {
  const configured = vscode.workspace.getConfiguration('lerta', document.uri).get('path')
  if (configured) return configured
  const folder = vscode.workspace.getWorkspaceFolder(document.uri)
  const repositoryLerta = folder && path.join(folder.uri.fsPath, 'bin', 'lerta')
  return repositoryLerta && fs.existsSync(repositoryLerta) ? repositoryLerta : 'lerta'
}

// The server's positions are in UTF-16 units, as VS Code's are, since the client does not offer
// UTF-32: they need no conversion, though they differ from the columns that lerta build prints,
// in code points, after a character above U+FFFF.
const toPosition = ({ line, character }) => new vscode.Position(line, character)

const toRange = ({ start, end }) => new vscode.Range(toPosition(start), toPosition(end))

// A diagnostic at a point covers the word there in its document, if it is open, so that it shows.
function toDiagnostic({ range, severity, message }, document) {
  const start = toPosition(range.start)
  const shown = document?.getWordRangeAtPosition(start) ?? new vscode.Range(start, start.translate(0, 1))
  const kind = severity === 2 ? vscode.DiagnosticSeverity.Warning : vscode.DiagnosticSeverity.Error
  const diagnostic = new vscode.Diagnostic(shown, message, kind)
  diagnostic.source = 'lerta'
  return diagnostic
}

module.exports = { activate }
