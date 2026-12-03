"""The cases of plan/wave5/port.md 4.9, in the format of tools/parity/case, over the phase 3 seed of
tools/parity/old (`parity_old seed`: 20 events from 1,800,000,000, 128 people, reservations 1 to 2,000, 100 per
event, party 2 + n mod 5, all in sync). The reservation store holds 2,048, so a run from the seed books 48. Every case starts with one tick, so the base case `ticks 1` alone gives the
cost of opening the seed, which the timing subtracts."""

CASE_TIME = 1760000000
CREDENTIAL = "token:caller01"
CALLERS = 16
PEOPLE = 128
RESERVATIONS = 2000
TABLES = 100
EVENT_BASE = 0x10000
RESERVATION_BASE = 0x20000
W1_RUNS = 400
W1_PAIRS = 125
W2_RUNS = 100
W2_CALLS = 1000
SAMPLE_CALLS = 1000
STORE_ROOM = 48
BOOK_RUNS = 21
IDLE_SECONDS = 3600


def uuid_of(number):
    text = number.to_bytes(4, "little").hex() + "00" * 12
    return "-".join([text[0:8], text[8:12], text[12:16], text[16:20], text[20:32]])


def reservation(number):
    return uuid_of(RESERVATION_BASE + number)


def event(index):
    return uuid_of(EVENT_BASE + index)


def head(name, ticks=1):
    return ["case " + name, "at %d" % CASE_TIME, "ticks %d" % ticks]


def call(form, arguments):
    return "call %s %s %s" % (CREDENTIAL, form, arguments)


def text(lines):
    return "\n".join(lines) + "\n"


def base_case():
    return text(head("base"))


def idle_case(seconds):
    return text(head("idle", 1 + seconds))


def person(index):
    others = PEOPLE - CALLERS
    return CALLERS + 1 + index % others


def people_update(index):
    if index % 2 == 0:
        return call("people.update", '{"person":%d,"name":"Bench Name %d"}' % (person(index), index))
    return call("people.update", '{"person":%d,"email":"bench%d@example.org"}' % (person(index), index))


def changeable():
    """Reservations whose party (2 + n mod 5) is neither 2 nor 6, so either new size changes it."""
    return [number for number in range(1, RESERVATIONS + 1) if number % 5 in (1, 2, 3)]


def reservations_update(index, number):
    size = 6 if index % 2 == 0 else 2
    return call("reservations.update", '{"reservation_id":"%s","party_size":%d}' % (reservation(number), size))


def w1_case():
    numbers = changeable()
    lines = head("w1")
    for index in range(W1_PAIRS):
        lines.append(people_update(index))
        lines.append(reservations_update(index, numbers[index]))
    return text(lines)


def w2_case(run):
    lines = head("w2-%d" % run)
    for index in range(W2_CALLS):
        if index % 2 == 0:
            lines.append(call("people.list", "{}"))
        else:
            number = (run * W2_CALLS + index) % RESERVATIONS + 1
            lines.append(call("reservations.get", '{"reservation_id":"%s"}' % reservation(number)))
    return text(lines)


def book(index):
    arguments = '{"event_id":"%s","table":"B%03d","party_size":2,"arrival":"21:00","guest_name":"Guest B%d"}'
    return call("reservations.book", arguments % (event(index % 20), index // 20 + 1, index))


def cancel(number):
    return call("reservations.cancel", '{"reservation_id":"%s","reason":"bench"}' % reservation(number))


def reinstate(number):
    return call("reservations.reinstate", '{"reservation_id":"%s"}' % reservation(number))


def sample(action, run):
    """One run of a sample of `action` (M3): (seeded, case lines before the sample, the sample's calls)."""
    first = run * 250
    if action == "people.add":
        return False, [], [call("people.add", '{"name":"Added %d"}' % index) for index in range(125)]
    if action == "people.remove":
        return True, [], [call("people.remove", '{"person":%d}' % (CALLERS + 1 + index)) for index in range(100)]
    if action == "people.update":
        return True, [], [people_update(index) for index in range(SAMPLE_CALLS)]
    if action == "people.list":
        return True, [], [call("people.list", "{}") for _ in range(SAMPLE_CALLS)]
    return reservation_sample(action, run, first)


def reservation_sample(action, run, first):
    numbers = list(range(first + 1, first + 251))
    if action == "reservations.book":
        count = min(STORE_ROOM, SAMPLE_CALLS - run * STORE_ROOM)
        return True, [], [book(index) for index in range(count)]
    if action == "reservations.update":
        changeables = changeable()[run * 250:run * 250 + 250]
        return True, [], [reservations_update(index, number) for index, number in enumerate(changeables)]
    if action == "reservations.cancel":
        return True, [], [cancel(number) for number in numbers]
    if action == "reservations.reinstate":
        halves = list(range(run * 125 + 1, run * 125 + 126))
        return True, [cancel(number) for number in halves], [reinstate(number) for number in halves]
    if action == "reservations.get":
        return True, [], [call("reservations.get", '{"reservation_id":"%s"}' % reservation(index % RESERVATIONS + 1))
                          for index in range(SAMPLE_CALLS)]
    return True, [], [call("reservations.list", '{"event_id":"%s"}' % event(index % 20)) for index in range(SAMPLE_CALLS)]


SAMPLE_RUNS = {"people.list": 1, "people.add": 8, "people.update": 1, "people.remove": 10, "reservations.list": 1,
               "reservations.get": 1, "reservations.update": 4, "reservations.cancel": 4, "reservations.reinstate": 8,
               "reservations.book": BOOK_RUNS}


def sample_cases(action, run):
    """The case with the sample and its base (the same case without the sample), and the number of sample calls."""
    seeded, before, calls = sample(action, run)
    name = action.replace(".", "-") + "-%d" % run
    return seeded, text(head(name) + before + calls), text(head(name) + before), len(calls)
