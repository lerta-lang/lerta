" Starts the compiler's language server for the buffer through Neovim's own LSP client, if the
" lerta command is there. Its root is the repository that holds the buffer, or else the buffer's
" directory: the server finds references in the files under it, and Neovim reuses the client of a
" root for its buffers. Another filetype leaves the buffer to no Lerta server: what it returns goes
" after b:undo_ftplugin.
function! lerta#start_lsp() abort
  if !has('nvim-0.8') || !executable(get(g:, 'lerta_path', 'lerta'))
    return ''
  endif
  lua << EOF
    local dir = vim.fs.dirname(vim.api.nvim_buf_get_name(0))
    local repository = vim.fs.find('.git', { upward = true, path = dir })[1]
    local root_dir = repository and vim.fs.dirname(repository) or dir
    vim.lsp.start({ name = 'lerta', cmd = { vim.g.lerta_path or 'lerta', 'lsp' }, root_dir = root_dir })
EOF
  " get_clients replaces get_active_clients from Neovim 0.10. The `lua` goes in an `exe`, so that
  " what is appended after it is a command of its own rather than more Lua.
  return " | exe 'lua for _, client in ipairs((vim.lsp.get_clients or vim.lsp.get_active_clients)({ bufnr = 0, name = \"lerta\" })) do vim.lsp.buf_detach_client(0, client.id) end'"
endfunction
