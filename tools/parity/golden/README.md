# tools/parity/golden: what the old server declares

Written once by the old runner (`tools/parity/old`, T600b) with `parity_old golden tools/parity/golden`, from the old
app's registry as it stands (`plan/wave5/port.md` 6.1, ruling AJ1). Nothing here is edited by hand; a change of the
old registry is followed by a new run, and `old_golden_test` and `old_rows_test` fail until it is.

| File | Content | Target, symbol |
|---|---|---|
| `tools_list.json` | the body of the old server's answer to `tools/list` (legacy era, version `2025-11-25`, JSON-RPC id 1, no caller): the 15 families | `:tools_list`, `golden_tools_list` |
| `initialize.json` | the body of its answer to `initialize` (version `2025-11-25`) | `:initialize`, `golden_initialize` |
| `rows/<family>.txt` | one family of the old registry: its row, its actions and every tool of its toolset | `:rows_<family>`, `golden_rows_<family>` |
| `rows/server.txt` | the server row | `:rows_server`, `golden_rows_server` |

The golden `tools/list` cannot stand for the tool rows: the old server lists families, so a tool's own bytes never
appear in it. Catalog and Front table tasks compare their rows with the `rows/` files through these `c_embed`
targets (`<symbol>` and `<symbol>_len`).

## Row files

One field a line, `<key> <value>`, in the order below; a text value is escaped as a transcript escapes it
(`tools/parity/case`: `\\`, `\n`, `\r`, `\t`, `\xHH` for other control bytes and DEL; every other byte as it is), so
each value is exactly one line; numbers are decimal.

```
family.order <index in the registry's families>
family.name, family.title, family.summary
then per action, in the family's order:
action.order <index>, action.family, action.name, action.summary, action.tool
toolset.order <index in the registry's toolsets>
toolset.name
then per tool, in the toolset's order (the index CLUB_CALLED stores):
tool.order <index>, tool.name, tool.title, tool.description, tool.schema, tool.flags <MCP_TOOL_* bits>
```

`server.txt`: `server.name`, `server.version`, `server.instructions`, `server.families`, `server.toolsets`.
