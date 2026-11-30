#include "systems/club/root/app/src/registry.h"

#include "systems/club/access/keysync/keysync.h"
#include "systems/club/calendar/cal/cal.h"
#include "systems/club/calendar/caltool/caltool.h"
#include "systems/club/d1/d1sync/d1sync.h"
#include "systems/club/feedback/reqtool/reqtool.h"
#include "systems/club/feedback/requests/requests.h"
#include "systems/club/icash/icashsync/icashsync.h"
#include "systems/club/money/forecast/forecast.h"
#include "systems/club/money/ledger/ledger.h"
#include "systems/club/money/ledgertool/ledgertool.h"
#include "systems/club/money/moneytool/moneytool.h"
#include "systems/club/money/sales/sales.h"
#include "systems/club/people/people/people.h"
#include "systems/club/people/peopletool/peopletool.h"
#include "systems/club/pos/catalog/catalog.h"
#include "systems/club/pos/postool/postool.h"
#include "systems/club/reservations/resv/resv.h"
#include "systems/club/reservations/resvtool/resvtool.h"
#include "systems/club/root/synctool/synctool.h"
#include "systems/club/staff/shifts/shifts.h"
#include "systems/club/staff/shifttool/shifttool.h"

const club_module_t *const app_modules[] = {
    &cal_module,
    &people_module,
    &requests_module,
    &sales_module,
    &forecast_module,
    &catalog_module,
    &resv_module,
    &shifts_module,
    &icashsync_module,
    &keysync_module,
    &d1sync_module,
    &ledger_module,
};

const size_t app_n_modules = sizeof app_modules / sizeof app_modules[0];

const club_toolset_t *const app_toolsets[] = {
    &caltool_toolset,
    &peopletool_toolset,
    &synctool_toolset,
    &reqtool_toolset,
    &moneytool_toolset,
    &postool_toolset,
    &resvtool_toolset,
    &shifttool_toolset,
    &ledgertool_toolset,
};

const size_t app_n_toolsets = sizeof app_toolsets / sizeof app_toolsets[0];

const club_adapter_t *const app_adapters[] = {
    &icash_adapter,
    &access_adapter,
    &d1_adapter,
};

const size_t app_n_adapters = sizeof app_adapters / sizeof app_adapters[0];
