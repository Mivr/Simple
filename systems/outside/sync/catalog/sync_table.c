#include <stddef.h>

#include "systems/outside/sync/catalog/sync_catalog.h"

const declare_tool sync_rows[] = {
    {.name = "get_sync_status",
     .title = "Show sync status of outside systems",
     .description = "Shows, for each outside system this server mirrors (for example the point of sale), when data was last "
                    "pulled from it successfully, when a call to it last failed and why, how many changes made here are "
                    "still waiting to be sent or have failed, how many outside records were skipped as invalid (only when "
                    "there are any), and whether a call is running now. Times are local time as YYYY-MM-DD HH:MM, for "
                    "example 2026-12-05 22:00. Read-only: it changes nothing and calls no outside system.",
     .schema = "{\"type\":\"object\",\"properties\":{},\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "sync_now",
     .title = "Sync outside systems now",
     .description = "Asks the server to pull from and push to its outside systems now instead of waiting for the next "
                    "scheduled sync. Give system (a name that get_sync_status lists) to sync one system, or leave it out "
                    "to sync all. The sync runs in the background a few seconds later: this tool does not wait for it and "
                    "does not report its result, so call get_sync_status afterwards. Asking again while a sync runs does "
                    "no harm.",
     .schema = "{\"type\":\"object\",\"properties\":{\"system\":{\"type\":\"string\",\"description\":\"Name of one outside "
               "system as get_sync_status lists it. Leave out to sync all.\"}},\"additionalProperties\":false}",
     .annotations = DECLARE_IDEMPOTENT},
};

const declare_table sync_table = {
    .tools = sync_rows,
    .tool_count = SYNC_TOOLS,
};
