#include <string.h>

#include "systems/club/bank/payreq/payreq.h"
#include "systems/club/books/closetool/src/closetool_docs.h"
#include "systems/club/books/closetool/src/closetool_internal.h"

static const mcp_tool_t closetool_tools[] = {
    {{"get_month_status", 16}, {"Show the month-end checklist", 28},
     {closetool_status_description, sizeof closetool_status_description - 1u},
     {closetool_status_schema, sizeof closetool_status_schema - 1u}, closetool_status_tool, MCP_TOOL_READ_ONLY},
    {{"confirm_month_item", 18}, {"Confirm or waive a month-end step", 33},
     {closetool_confirm_description, sizeof closetool_confirm_description - 1u},
     {closetool_confirm_schema, sizeof closetool_confirm_schema - 1u}, closetool_confirm_tool, MCP_TOOL_IDEMPOTENT},
    {{"list_fiscal_devices", 19}, {"List fiscal devices", 19},
     {closetool_devices_description, sizeof closetool_devices_description - 1u},
     {closetool_devices_schema, sizeof closetool_devices_schema - 1u}, closetool_devices_tool, MCP_TOOL_READ_ONLY},
    {{"set_fiscal_device", 17}, {"Add or change a fiscal device", 29},
     {closetool_set_device_description, sizeof closetool_set_device_description - 1u},
     {closetool_set_device_schema, sizeof closetool_set_device_schema - 1u}, closetool_set_device_tool, 0},
    {{"submit_fiscal_report", 20}, {"Submit a fiscal device's monthly report", 39},
     {closetool_submit_report_description, sizeof closetool_submit_report_description - 1u},
     {closetool_submit_report_schema, sizeof closetool_submit_report_schema - 1u}, closetool_submit_report_tool,
     MCP_TOOL_IDEMPOTENT},
    {{"get_fiscal_month", 16}, {"Compare fiscal reports with receipts", 36},
     {closetool_fiscal_description, sizeof closetool_fiscal_description - 1u},
     {closetool_fiscal_schema, sizeof closetool_fiscal_schema - 1u}, closetool_fiscal_tool, MCP_TOOL_READ_ONLY},
    {{"set_supplier_class", 18}, {"Set a supplier's expense class", 30},
     {closetool_set_class_description, sizeof closetool_set_class_description - 1u},
     {closetool_set_class_schema, sizeof closetool_set_class_schema - 1u}, closetool_set_class_tool,
     MCP_TOOL_IDEMPOTENT},
    {{"get_month_pnl", 13}, {"Show the month's profit and loss", 32},
     {closetool_pnl_description, sizeof closetool_pnl_description - 1u},
     {closetool_pnl_schema, sizeof closetool_pnl_schema - 1u}, closetool_pnl_tool, MCP_TOOL_READ_ONLY},
    {{"export_month", 12}, {"Export the accountant's package", 31},
     {closetool_export_description, sizeof closetool_export_description - 1u},
     {closetool_export_schema, sizeof closetool_export_schema - 1u}, closetool_export_tool, MCP_TOOL_READ_ONLY},
    {{"close_month", 11}, {"Close a month", 13},
     {closetool_close_description, sizeof closetool_close_description - 1u},
     {closetool_close_schema, sizeof closetool_close_schema - 1u}, closetool_close_tool, 0},
    {{"reopen_month", 12}, {"Reopen a closed month", 21},
     {closetool_reopen_description, sizeof closetool_reopen_description - 1u},
     {closetool_reopen_schema, sizeof closetool_reopen_schema - 1u}, closetool_reopen_tool, MCP_TOOL_DESTRUCTIVE},
};

static uint8_t request_status(const void *slice, uint32_t request) {
    return (uint8_t)payreq_status(slice, request, NULL);
}

static bool closetool_bind(void *ctx, const club_env_t *env) {
    closetool_ctx_t *bound = ctx;
    if (bound == NULL) return false;
    memset(bound, 0, sizeof *bound);
    if (env == NULL || env->call == NULL) return false;
    bound->env = *env;
    bound->invoice_requests.status = request_status;
    return true;
}

const club_toolset_t closetool_toolset = {
    .name = "monthend",
    .tools = closetool_tools,
    .n_tools = sizeof closetool_tools / sizeof closetool_tools[0],
    .ctx_bytes = sizeof(closetool_ctx_t),
    .bind = closetool_bind,
};
