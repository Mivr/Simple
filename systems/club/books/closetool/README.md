# closetool: the `monthend` tool family

The month-end checklist, fiscal reports, supplier classes, profit and loss, the accountant's package and the close.
The contract is `plan/wave4/close.md` section 6.

Status: header and an empty toolset (`n_tools` 0); the implementation is task T402-closetool. `closetool_ctx_t` holds
the checklist, the fiscal checks and comparisons and a page of rows, so none of them lives on a stack frame.
