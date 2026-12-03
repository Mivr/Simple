#include <string.h>

#include "systems/money/foreign/money_foreign.h"
#include "systems/money/shared/money_venue/tests/money_venue_model.h"

static void reject(money_venue_people *model) {
    if (model->n_rejected != UINT32_MAX) model->n_rejected += 1;
}

static money_venue_person *known(money_venue_people *model, uint32_t person) {
    if (person == 0 || person > model->n_people || person > PEOPLE_CAP) return NULL;
    return &model->person[person - 1u];
}

static void put(char *field, size_t capacity, const unsigned char *text, uint32_t count) {
    memset(field, 0, capacity);
    memcpy(field, text, count);
}

static void apply_added(money_venue_people *model, const unsigned char *payload, uint32_t length) {
    people_added head;
    money_venue_person *target;
    memcpy(&head, payload, sizeof head);
    if (head.person == 0 || head.person > PEOPLE_CAP || head.person - 1u > model->n_people ||
        head.name_bytes > PEOPLE_NAME_MAX || head.email_bytes > PEOPLE_EMAIL_MAX ||
        length - sizeof head != (uint32_t)head.name_bytes + head.email_bytes) {
        reject(model);
        return;
    }
    target = &model->person[head.person - 1u];
    memset(target, 0, sizeof *target);
    target->number = head.person;
    target->active = 1;
    put(target->name, sizeof target->name, payload + sizeof head, head.name_bytes);
    put(target->email, sizeof target->email, payload + sizeof head + head.name_bytes, head.email_bytes);
    if (head.person > model->n_people) model->n_people = head.person;
}

static void apply_text(money_venue_people *model, uint16_t kind, const unsigned char *payload, uint32_t length) {
    people_named head;
    money_venue_person *target;
    bool name = kind == MONEY_FOREIGN_PEOPLE_NAMED;
    memcpy(&head, payload, sizeof head);
    target = known(model, head.person);
    if (target == NULL || head.name_bytes > (name ? PEOPLE_NAME_MAX : PEOPLE_EMAIL_MAX) ||
        length - sizeof head != head.name_bytes) {
        reject(model);
        return;
    }
    if (name) put(target->name, sizeof target->name, payload + sizeof head, head.name_bytes);
    else put(target->email, sizeof target->email, payload + sizeof head, head.name_bytes);
}

void model_people_apply(money_venue_people *model, uint16_t kind, const unsigned char *payload, uint32_t length) {
    people_removed removed;
    money_venue_person *target;
    if (kind == MONEY_FOREIGN_PEOPLE_ADDED) apply_added(model, payload, length);
    if (kind == MONEY_FOREIGN_PEOPLE_NAMED || kind == MONEY_FOREIGN_PEOPLE_EMAIL_SET) apply_text(model, kind, payload, length);
    if (kind != MONEY_FOREIGN_PEOPLE_REMOVED) return;
    memcpy(&removed, payload, sizeof removed);
    target = known(model, removed.person);
    if (target == NULL) reject(model);
    else target->active = 0;
}
