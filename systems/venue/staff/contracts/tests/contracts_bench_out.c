#include <stdbool.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/contracts/tests/contracts_bench.h"

uint32_t contracts_bench_count(void) {
    return bench_output_count();
}

static const unsigned char *payload_at(uint32_t index, uint16_t kind) {
    const bench_output *seen = contracts_bench_output_at(index);
    if (seen == NULL || seen->kind != kind) return NULL;
    return seen->bytes;
}

uint16_t contracts_bench_kind(uint32_t index) {
    const bench_output *seen = contracts_bench_output_at(index);
    return seen != NULL ? seen->kind : EV_NO_KIND;
}

staff_answered_records contracts_bench_answered(uint32_t index) {
    staff_answered_records answered;
    const unsigned char *payload = payload_at(index, STAFF_ANSWERED_RECORDS);
    memset(&answered, 0, sizeof answered);
    if (payload != NULL) memcpy(&answered, payload, sizeof answered);
    return answered;
}

staff_contract_refusal contracts_bench_refusal(uint32_t index) {
    staff_contract_refusal refusal;
    const unsigned char *payload = payload_at(index, STAFF_CONTRACTS_REJECTED);
    memset(&refusal, 0, sizeof refusal);
    if (payload != NULL) memcpy(&refusal, payload, sizeof refusal);
    return refusal;
}

staff_contract bench_contract_at(uint32_t index) {
    staff_contract contract;
    const unsigned char *payload = payload_at(index, STAFF_CONTRACTS_CONTRACT_SET);
    memset(&contract, 0, sizeof contract);
    if (payload != NULL) memcpy(&contract, payload, sizeof contract);
    return contract;
}

staff_approval bench_approved_at(uint32_t index) {
    staff_approval approval;
    const unsigned char *payload = payload_at(index, STAFF_CONTRACTS_APPROVED);
    memset(&approval, 0, sizeof approval);
    if (payload != NULL) memcpy(&approval, payload, sizeof approval);
    return approval;
}

staff_planned bench_planned_at(uint32_t index) {
    staff_planned planned;
    const unsigned char *payload = payload_at(index, STAFF_CONTRACTS_PLANNED_SET);
    memset(&planned, 0, sizeof planned);
    if (payload != NULL) memcpy(&planned, payload, sizeof planned);
    return planned;
}

uint8_t contracts_bench_outcome(void) {
    uint32_t count = contracts_bench_count();
    if (count == 0) return 0;
    return contracts_bench_answered(count - 1u).outcome;
}

uint8_t contracts_bench_reason(void) {
    uint32_t count = contracts_bench_count();
    if (count == 0) return 0;
    return contracts_bench_kind(count - 1u) == STAFF_ANSWERED_RECORDS ? contracts_bench_answered(count - 1u).reason : 0xFF;
}

uint8_t contracts_bench_verdict(evtest_rc sent_ok) {
    if (sent_ok != EVTEST_OK) return 0xFE;
    if (contracts_bench_outcome() == STAFF_OUTCOME_REFUSED) return contracts_bench_reason();
    return contracts_bench_outcome() == STAFF_OUTCOME_UNCHANGED ? BENCH_NOTHING : BENCH_ACCEPTED;
}

uint8_t bench_put_verdict(const staff_contract *contract) {
    return contracts_bench_verdict(bench_send_put(contract));
}

uint8_t bench_role_verdict(uint8_t position, uint8_t role) {
    return contracts_bench_verdict(bench_send_role(position, role));
}

bool contracts_bench_put(const staff_contract *contract) {
    return bench_put_verdict(contract) == BENCH_ACCEPTED;
}

bool contracts_bench_role(uint8_t position, uint8_t role) {
    return bench_role_verdict(position, role) == BENCH_ACCEPTED;
}

