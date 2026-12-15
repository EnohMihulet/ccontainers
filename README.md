# ccontainers

Small, header-only C99 containers with explicit error handling, pluggable
allocators, and a freestanding mode. Drop a header into your project, pick a
type prefix, and use it — no build step, no dependencies beyond the standard
library (and even that is optional).

Containers so far:

| Header | Container | Style |
| --- | --- | --- |
| [`dynamic_array.h`](dynamic_array.h) | Growable contiguous array | macro-generated typed API |
| [`ring_buffer.h`](ring_buffer.h) | Double-ended ring buffer (grows, never overwrites) | macro-generated typed API |
| [`priority_queue.h`](priority_queue.h) | Binary heap with comparator context and bulk construction | macro-generated typed API |
| [`string_builder.h`](string_builder.h) | Growable byte string builder | single-header, `sb_*` API |

## Why

C has no standard containers, and most header libraries make one of three
tradeoffs: they are macro-only and unreadable, they hardcode `malloc`, or they
assume a hosted libc. This library tries to avoid all three:

- **Typed API without casts.** `DYNAMIC_ARRAY_DECLARE(PREFIX, TYPE)` expands to
  real functions returning `TYPE*`, so the compiler checks everything.
- **Your allocator, your rules.** Every container accepts a
  `container_allocator` at init. Pass `NULL` to get `malloc`/`free`, or supply
  an arena/pool/`bump` and the container never touches the heap behind your back.
- **Freestanding-friendly.** Define `*_NO_STDLIB` before including and the
  `malloc`/`free` adapter disappears; `NULL` init then fails cleanly instead of
  silently linking libc. Only freestanding standard headers are required.
- **Errors you can see.** Fallible operations return `0` on success and `1` on
  failure, and a failure never changes the container. No `errno`, no hidden
  state, no aborting on allocation failure.
- **Read-only iterators.** One uniform pattern for arrays and ring buffers, with
  borrowed `const` pointers and no allocation.

It works equally well as a hosted-C convenience library or as an embedded /
freestanding building block.

## Quick start

### Dynamic array

```c
#include "dynamic_array.h"

typedef struct { int x, y; } Point;

DYNAMIC_ARRAY_DECLARE(point_vec, Point)   /* at file scope, no semicolon */

int main(void) {
    point_vec_dynamic_array points;

    point_vec_init(&points, NULL);        /* NULL -> malloc/free */
    point_vec_push_back(&points, (Point){1, 2});
    point_vec_push_back(&points, (Point){3, 4});
    point_vec_insert(&points, 1, (Point){9, 9});

    for (size_t i = 0; i < point_vec_size(&points); i++)
        point_vec_at(&points, i)->x *= 10;

    point_vec_destroy(&points);           /* frees storage, resets the object */
}
```

`DYNAMIC_ARRAY_DEFINE(point_vec, Point)` goes in **exactly one** `.c` file of
your program. Both macros may be used directly inside a `.c` file if you don't
need to share the type.

### Ring buffer

A deque that grows when full — insertion never overwrites, and indices are
logical (front-to-back), not physical slots.

```c
#include "ring_buffer.h"

RING_BUFFER_DECLARE(intq, int)

int main(void) {
    intq_ring_buffer q;
    intq_init(&q, NULL);

    intq_push_back(&q, 20);
    intq_push_front(&q, 10);

    int value;
    intq_pop_front(&q, &value);           /* value == 10 */

    intq_destroy(&q);
}
```

### String builder

```c
/* string_builder.c */
#define STRING_BUILDER_IMPLEMENTATION
#include "string_builder.h"
```

```c
/* any other file */
#include "string_builder.h"

void greet(string_builder* sb) {
    sb_append(sb, "hello, ");
    sb_append(sb, "world");
    sb_append_char(sb, '!');
    puts(sb_cstr(sb));                    /* "hello, world!" */
}
```

`sb_take` hands the buffer over without copying, so you can transfer ownership
and release it with the allocator that produced it.

### Priority queue

The comparator returns true when its first element has higher priority.
Elements and comparator settings must retain their ordering while queued.

```c
#include "dynamic_array.h"
#include "priority_queue.h"

DYNAMIC_ARRAY_DECLARE(ints, int)
DYNAMIC_ARRAY_DEFINE(ints, int)
PRIORITY_QUEUE_DECLARE(pq, int)
PRIORITY_QUEUE_DEFINE(pq, int)

static bool higher_priority(void* context, const int* a, const int* b) {
    (void)context;
    return *a > *b;
}

static int array_next(void* context, const int** out) {
    return ints_iter_next(context, out);
}

/* values must be initialized. Returns 0 on success, 1 on failure. */
int consume_batch(const ints_dynamic_array* values) {
    pq_priority_queue queue;
    if (pq_init(&queue, NULL, higher_priority, NULL)) return 1;

    ints_iter it = ints_iter_begin(values);
    int result = pq_construct(&queue, 100, array_next, &it);
    if (!result) {
        int value;
        while (!pq_dequeue(&queue, &value)) {
            /* Use value; highest priority comes first. */
        }
    }
    pq_destroy(&queue);
    return result;
}
```

`construct` requires an empty, initialized queue. It copies at most `n` elements,
stopping earlier if the source is exhausted. It never calls `next` beyond that
limit; zero consumes nothing. Heap construction takes O(m) for m copied elements.
`next` returns `1` with a borrowed element pointer, `0` for exhaustion, or `-1`
for error. The pointer must remain valid until the next call.

Construction uses temporary storage and preserves the queue on failure, including
its previous capacity and storage pointer. Source advancement and callback side
effects cannot be undone. The caller owns and cleans up source context.

Use `enqueue` for individual insertions, `top` for read-only access, and `dequeue`
to remove the highest-priority element. The queue copies values; it does not own
resources referenced by those values or by either callback context.

### Iterators

Arrays and ring buffers use the same allocation-free forward/backward pattern:

```c
point_vec_iter it = point_vec_iter_begin(&points);
const Point* p;

while (point_vec_iter_next(&it, &p))      /* 1 = element, 0 = exhausted */
    use(p);

it = point_vec_iter_end(&points);         /* one past the last element */
while (point_vec_iter_prev(&it, &p))      /* reverse traversal */
    use(p);
```

## Conventions

The full contract is documented inline at the top of each header. The short
version:

- **Results:** fallible operations return `0` success / `1` failure; predicates
  return `1`/`0`. Failure leaves the container and any outputs unchanged.
- **Lifetime:** zero-initialize, then call `init` before other operations.
  `destroy` and `clear` accept `NULL` and zero-initialized objects.
- **Aliases:** elements are shallow copies. Anything the element owns is neither
  duplicated nor freed. Elements must tolerate relocation.
- **Pointers:** returned element pointers are *borrowed*. Any growth, `insert`,
  or `remove` may invalidate them or move them to a different element.
- **Outputs:** a non-NULL `out` argument must point to storage outside the
  container's own backing allocation.
- **Growth:** `reserve` never shrinks and never reallocates within current
  capacity; `resize` zero-initializes new elements with `(TYPE){0}`.

## Custom allocators

```c
static void* arena_alloc(void* ctx, size_t n)    { return arena_push(ctx, n); }
static void  arena_free(void* ctx, void* p)      { (void)ctx; (void)p; }

container_allocator allocator = { arena_alloc, arena_free, &arena };

point_vec_init(&points, &allocator);  /* context must outlive the container */
```

Both callbacks are required and are copied at init. With `*_NO_STDLIB` defined,
`init(..., NULL)` returns failure — you must always bring your own allocator.

## Installation

Copy the header(s) you want into your project and include them. There is
nothing to compile or install.

```sh
curl -O https://raw.githubusercontent.com/EnohMihulet/ccontainers/main/dynamic_array.h
```

Requires a C99 compiler. Headers are self-contained; `container_allocator` is
defined once behind a shared include guard, so you can include several
containers in the same translation unit.

### Freestanding / no-stdlib use

Define the matching macro **before the first inclusion** in every translation
unit that includes the header:

```sh
cc -ffreestanding -DDYNAMIC_ARRAY_NO_STDLIB -DRING_BUFFER_NO_STDLIB \
   -DSTRING_BUILDER_NO_STDLIB -c your_code.c
```

`string_builder` also skips `sb_append_format` in this mode, since it needs
`vsnprintf`.

## Roadmap

Planned containers:

- **Hash map** — open addressing, custom allocator, same error conventions.
- **Fixed-capacity array** — bounded storage that rejects growth instead of
  allocating.
