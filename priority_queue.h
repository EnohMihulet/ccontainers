#ifndef PRIORITY_QUEUE_H
#define PRIORITY_QUEUE_H

/* Stores shallow element copies in a binary heap; top has the highest priority.
 * Capacity: grows geometrically on enqueue, limited by allocation and size_t.
 * Initialization: call init before use; zero initialization permits clear/destroy.
 * Destroy before reinitializing an owning queue. Copying its struct does not clone it.
 * Concurrency: no internal synchronization. Callers must serialize shared access.
 *
 * C99 or later. Invoke PRIORITY_QUEUE_DECLARE(PREFIX, TYPE) at file scope without
 * a semicolon; put shared declarations in a guarded header. Invoke DEFINE with
 * matching arguments in exactly one translation unit. Prefixes must be unique.
 * TYPE must be complete, assignable, and relocatable; use typedefs for pointer
 * types or types containing commas. Referenced resources are not copied or freed.
 * Define PRIORITY_QUEUE_NO_STDLIB before inclusion to require a custom allocator.
 *
 * Unless noted, queue pointers must be non-NULL and initialized. Fields are for
 * inspection; change them through the API. Do not change stored priorities,
 * including through pointers stored as elements. Equal priorities are not stable.
 * Fallible operations return 0 on success, 1 on failure and preserve the queue
 * and outputs on failure. Callback side effects, including source advancement,
 * cannot be rolled back. */

#include <stddef.h>
#include <stdbool.h>
#ifndef PRIORITY_QUEUE_NO_STDLIB
#include <stdlib.h>
#endif

#ifndef CONTAINER_ALLOCATOR
#define CONTAINER_ALLOCATOR

typedef struct {
	/* Return storage aligned for the requested types, or NULL on failure. */
	void* (*allocate)(void* context, size_t bytes);
	void (*deallocate)(void* context, void* memory);
	void* context;
} container_allocator;

#endif // CONTAINER_ALLOCATOR

#define PRIORITY_QUEUE_DECLARE(PREFIX, TYPE) PRIORITY_QUEUE_INTERNAL_DECLARE(PREFIX, TYPE)
#define PRIORITY_QUEUE_DEFINE(PREFIX, TYPE) PRIORITY_QUEUE_INTERNAL_DEFINE(PREFIX, TYPE)

#define PRIORITY_QUEUE_INTERNAL_DECLARE(PREFIX, TYPE)                                                                 \
/* True when a has higher priority than b; must define a strict weak ordering. */                                     \
/* Context is borrowed until destroy; ordering must stay consistent while nonempty. */                                \
typedef bool (*PREFIX##_comparator)(void* context, const TYPE* a, const TYPE* b);                                     \
                                                                                                                      \
/* Yields a borrowed element through out: 1 for an element, 0 for exhaustion,
 * -1 for error. On 1, *out must be non-NULL and valid until the next call.
 * context is caller-owned and may be NULL if the callback permits it.
 * The callback must not modify the destination queue. */                                                          \
typedef int (*PREFIX##_next)(void* context, const TYPE** out);                                                        \
                                                                                                                      \
typedef struct PREFIX##_priority_queue {                                                                              \
	size_t size, capacity;                                                                                        \
	PREFIX##_comparator comparator;                                                                               \
	void* comparator_context;                                                                                     \
	container_allocator allocator;                                                                                \
	TYPE* data;                                                                                                   \
} PREFIX##_priority_queue;                                                                                            \
                                                                                                                      \
/* Initializes prioq without allocating. prioq must not own storage; destroy it
 * before reinitializing. comparator must be non-NULL; comparator_context is
 * borrowed until destroy. allocator is copied and requires both callbacks;
 * its context must outlive allocations. NULL selects malloc/free.
 * On success, returns 0. On failure, returns 1 without changing prioq, including
 * when allocator is NULL with PRIORITY_QUEUE_NO_STDLIB defined. */                                                \
int PREFIX##_init(PREFIX##_priority_queue* prioq, const container_allocator* allocator,                               \
	PREFIX##_comparator comparator, void* comparator_context);                                                    \
                                                                                                                      \
/* Copies at most n elements from next(context, ...) into an empty prioq.
 * next must be non-NULL, even when n is zero. Stops on exhaustion or after n
 * elements, without an extra call to check exhaustion. n == 0 is a no-op.
 * Allocates temporary storage even if existing capacity suffices, to preserve
 * prioq on error; retains at least its old
 * capacity on success. Source state and element lifetimes belong to the caller.
 * Copies and heapifies m yielded elements in O(m), excluding callback costs.
 * On success, returns 0; size is m and capacity is at least n.
 * On failure, returns 1 without changing prioq; the source may have advanced.
 * Allocation/size errors and invalid arguments are rejected before calling next.
 * Callback errors discard all copied elements without freeing their resources. */                               \
int PREFIX##_construct(PREFIX##_priority_queue* prioq, size_t n, PREFIX##_next next, void* context);                            \
                                                                                                                      \
/* Releases backing storage and resets prioq, not element-owned resources.
 * Accepts NULL and zero-initialized objects. Invalidates all borrowed pointers. */                                \
void PREFIX##_destroy(PREFIX##_priority_queue* prioq);                                                                \
                                                                                                                      \
/* Removes all elements, retaining capacity, allocator, comparator, and context.
 * Accepts NULL and zero-initialized objects. */                                                                   \
void PREFIX##_clear(PREFIX##_priority_queue* prioq);                                                                  \
                                                                                                                      \
/* Returns the number of elements, or 0 for NULL. */                                                               \
size_t PREFIX##_size(const PREFIX##_priority_queue* prioq);                                                           \
                                                                                                                      \
/* Returns allocated capacity in elements, or 0 for NULL. */                                                      \
size_t PREFIX##_capacity(const PREFIX##_priority_queue* prioq);                                                       \
                                                                                                                      \
/* Returns 1 when empty or NULL, otherwise 0. */                                                                   \
int PREFIX##_is_empty(const PREFIX##_priority_queue* prioq);                                                          \
                                                                                                                      \
/* Returns a borrowed read-only pointer to the highest-priority element, or NULL
 * when empty or prioq is NULL. Growth, enqueue, dequeue, replace_top, construct, clear, and
 * destroy may invalidate it or change which element it refers to. */                                             \
const TYPE* PREFIX##_top(const PREFIX##_priority_queue* prioq);                                                       \
                                                                                                                      \
/* Replaces the highest-priority element and optionally returns the old value.
 * out may be NULL to discard it; otherwise it must point to writable TYPE
 * storage outside the queue's backing allocation.
 * Runs in O(log size) without allocating; preserves size and capacity.
 * On success, returns 0 and copies the removed value to non-NULL out.
 * On failure, returns 1 for an empty or NULL prioq; out remains unchanged. */                                     \
int PREFIX##_replace_top(PREFIX##_priority_queue* prioq, TYPE value, TYPE* out); \
\
/* Reserves capacity elements without changing size or ordering. Never shrinks;
 * requests within existing capacity, including zero, succeed without allocation.
 * On success, returns 0. On failure, returns 1 without changing prioq. */                                         \
int PREFIX##_reserve(PREFIX##_priority_queue* prioq, size_t capacity);                                                \
                                                                                                                      \
/* Copies value into the heap in O(log size), excluding buffer growth.
 * On success, returns 0. On failure, returns 1 without changing prioq. */                                         \
int PREFIX##_enqueue(PREFIX##_priority_queue* prioq, TYPE value);                                                     \
                                                                                                                      \
/* Removes the highest-priority element in O(log size), retaining capacity.
 * out may be NULL to discard it; otherwise it must point to writable TYPE
 * storage outside the queue's backing allocation.
 * On success, returns 0 and copies the removed value to non-NULL out.
 * On failure, returns 1 for an empty or NULL prioq; out remains unchanged. */                                     \
int PREFIX##_dequeue(PREFIX##_priority_queue* prioq, TYPE* out);                                                      \

	#ifndef PRIORITY_QUEUE_NO_STDLIB
	
	#define PRIORITY_QUEUE_INTERNAL_ALLOCATOR_FUNCTIONS(PREFIX)                                                   \
	static void* PREFIX##_internal_allocate(void* context, size_t bytes) {                                        \
		(void)context;                                                                                        \
		return malloc(bytes);                                                                                 \
	}                                                                                                             \
                                                                                                                      \
	static void PREFIX##_internal_deallocate(void* context, void* memory) {                                       \
		(void)context;                                                                                        \
		free(memory);                                                                                         \
	}
	
	#define PRIORITY_QUEUE_INTERNAL_SELECT_DEFAULT_ALLOCATOR(PREFIX, ALLOCATOR)                                   \
	do {                                                                                                          \
		(ALLOCATOR).allocate = PREFIX##_internal_allocate;                                                    \
		(ALLOCATOR).deallocate = PREFIX##_internal_deallocate;                                                \
		(ALLOCATOR).context = NULL;                                                                           \
	} while (0)
	
	#else
	
	#define PRIORITY_QUEUE_INTERNAL_ALLOCATOR_FUNCTIONS(PREFIX)
	#define PRIORITY_QUEUE_INTERNAL_SELECT_DEFAULT_ALLOCATOR(PREFIX, ALLOCATOR)                                   \
	do {                                                                                                          \
		return 1;                                                                                             \
	} while (0)
	
	#endif // PRIORITY_QUEUE_INTERNAL_SELECT_DEFAULT_ALLOCATOR

#define PRIORITY_QUEUE_INTERNAL_DEFINE(PREFIX, TYPE)                                                                  \
PRIORITY_QUEUE_INTERNAL_ALLOCATOR_FUNCTIONS(PREFIX)                                                                   \
static size_t PREFIX##_internal_parent(size_t i) {                                                                    \
	return (i - 1) / 2;                                                                                           \
}                                                                                                                     \
                                                                                                                      \
static size_t PREFIX##_internal_left(size_t i) {                                                                      \
	return i * 2 + 1;                                                                                             \
}                                                                                                                     \
                                                                                                                      \
static size_t PREFIX##_internal_right(size_t i) {                                                                     \
	return (i + 1) * 2;                                                                                           \
}                                                                                                                     \
                                                                                                                      \
static void PREFIX##_internal_heapify(PREFIX##_priority_queue* prioq, size_t i) {                                     \
	if (i >= prioq->size / 2) return;                                                                             \
	size_t l = PREFIX##_internal_left(i);                                                                         \
	size_t r = PREFIX##_internal_right(i);                                                                        \
	size_t x = i;                                                                                                 \
	if (l < prioq->size && prioq->comparator(prioq->comparator_context, &prioq->data[l], &prioq->data[i])) x = l; \
	if (r < prioq->size && prioq->comparator(prioq->comparator_context, &prioq->data[r], &prioq->data[x])) x = r; \
	if (x != i) {                                                                                                 \
		TYPE temp = prioq->data[x];                                                                           \
		prioq->data[x] = prioq->data[i];                                                                      \
		prioq->data[i] = temp;                                                                                \
		PREFIX##_internal_heapify(prioq, x);                                                                  \
	}                                                                                                             \
}                                                                                                                     \
                                                                                                                      \
static int PREFIX##_internal_grow(PREFIX##_priority_queue* prioq) {                                                   \
	if (!prioq) return 1;                                                                                         \
                                                                                                                      \
	size_t size = prioq->size;                                                                                    \
	size_t capacity = prioq->capacity;                                                                            \
	size_t maximum = (size_t)-1 / sizeof(TYPE);                                                                   \
                                                                                                                      \
	if (size == maximum) return 1;                                                                                \
	if (size == capacity) {                                                                                       \
		if (!capacity) capacity = maximum < 8 ? maximum : 8;                                                  \
		else capacity = capacity > maximum / 2 ? maximum : capacity * 2;                                      \
		if (PREFIX##_reserve(prioq, capacity)) return 1;                                                      \
	}                                                                                                             \
	return 0;                                                                                                     \
}                                                                                                                     \
                                                                                                                      \
int PREFIX##_init(PREFIX##_priority_queue* prioq, const container_allocator* allocator, \
	PREFIX##_comparator comparator, void* comparator_context) { \
\
	if (prioq == NULL || comparator == NULL) return 1;                                                            \
                                                                                                                      \
	container_allocator selected;                                                                                 \
	if (allocator) {                                                                                              \
		selected.allocate = allocator->allocate;                                                              \
		selected.deallocate = allocator->deallocate;                                                          \
		selected.context = allocator->context;                                                                \
	}                                                                                                             \
	else {                                                                                                        \
		PRIORITY_QUEUE_INTERNAL_SELECT_DEFAULT_ALLOCATOR(PREFIX, selected);                                   \
	}                                                                                                             \
	if (!selected.allocate || !selected.deallocate) return 1;                                                     \
                                                                                                                      \
	*prioq = (PREFIX##_priority_queue){0};                                                                        \
	prioq->comparator = comparator;                                                                               \
	prioq->comparator_context = comparator_context;                                                               \
	prioq->allocator = selected;                                                                                  \
	return 0;                                                                                                     \
}                                                                                                                     \
                                                                                                      \
int PREFIX##_construct(PREFIX##_priority_queue* prioq, size_t n, PREFIX##_next next, void* context) { \
	if (!prioq || !next) return 1;                                                                \
	if (prioq->size != 0) return 1;                                                               \
	if (!prioq->comparator || !prioq->allocator.allocate || !prioq->allocator.deallocate) return 1; \
	if (n == 0) return 0; \
                                                                                                       \
	/* Commit only after the source succeeds; its own state cannot be rolled back. */ \
	PREFIX##_priority_queue temporary = *prioq; \
	temporary.data = NULL; \
	temporary.capacity = 0; \
	if (PREFIX##_reserve(&temporary, n > prioq->capacity ? n : prioq->capacity)) return 1; \
                                                                                                       \
	for (size_t i = 0; i < n; i++) {                                                              \
		const TYPE* out = NULL; \
		int result = next(context, &out); \
		if (result == 0) break; \
		if (result != 1 || !out) { \
			PREFIX##_destroy(&temporary); \
			return 1; \
		} \
		temporary.data[temporary.size++] = *out; \
	}                                                                                             \
                                                                                                       \
	for (size_t i = temporary.size / 2; i > 0; i--) { \
		PREFIX##_internal_heapify(&temporary, i - 1); \
	}                                                                                             \
	PREFIX##_destroy(prioq); \
	*prioq = temporary; \
	return 0; \
}                                                                                                     \
                                                                                                                      \
void PREFIX##_destroy(PREFIX##_priority_queue* prioq) {                                                               \
	if (!prioq) return;                                                                                           \
	if (prioq->data) prioq->allocator.deallocate(prioq->allocator.context, prioq->data);                          \
	*prioq = (PREFIX##_priority_queue){0};                                                                        \
}                                                                                                                     \
                                                                                                                      \
void PREFIX##_clear(PREFIX##_priority_queue* prioq) {                                                                 \
	if (!prioq) return;                                                                                           \
	prioq->size = 0;                                                                                              \
}                                                                                                                     \
                                                                                                                      \
size_t PREFIX##_size(const PREFIX##_priority_queue* prioq) {                                                          \
	if (!prioq) return 0;                                                                                         \
	return prioq->size;                                                                                           \
}                                                                                                                     \
                                                                                                                      \
size_t PREFIX##_capacity(const PREFIX##_priority_queue* prioq) {                                                      \
	if (!prioq) return 0;                                                                                         \
	return prioq->capacity;                                                                                       \
}                                                                                                                     \
                                                                                                                      \
int PREFIX##_is_empty(const PREFIX##_priority_queue* prioq) {                                                         \
	if (!prioq) return 1;                                                                                         \
	return prioq->size == 0 ? 1 : 0;                                                                              \
}                                                                                                                     \
                                                                                                                      \
const TYPE* PREFIX##_top(const PREFIX##_priority_queue* prioq) {                                                      \
	if (!prioq || !prioq->data) return NULL;                                                                      \
	if (prioq->size == 0) return NULL;                                                                            \
	return &prioq->data[0];                                                                                       \
}                                                                                                                     \
                                                                                                                      \
int PREFIX##_replace_top(PREFIX##_priority_queue* prioq, TYPE value, TYPE* out) { \
	if (!prioq || !prioq->data) return 1; \
	if (prioq->size == 0) return 1; \
	\
	if (out) *out = prioq->data[0]; \
	prioq->data[0] = value; \
	PREFIX##_internal_heapify(prioq, 0); \
	return 0; \
} \
                                                                                                                      \
int PREFIX##_reserve(PREFIX##_priority_queue* prioq, size_t capacity) {                                               \
	if (!prioq) return 1;                                                                                         \
	if (capacity > (size_t)-1 / sizeof(TYPE)) return 1;                                                           \
	if (capacity <= prioq->capacity) return 0;                                                                    \
                                                                                                                      \
	container_allocator* allocator = &prioq->allocator;                                                           \
	if (!allocator->allocate || !allocator->deallocate) return 1;                                                 \
                                                                                                                      \
	TYPE* new_data = allocator->allocate(allocator->context, capacity * sizeof(TYPE));                            \
	if (!new_data) return 1;                                                                                      \
                                                                                                                      \
	for (size_t i = 0; i < prioq->size; i++) {                                                                    \
		new_data[i] = prioq->data[i];                                                                         \
	}                                                                                                             \
                                                                                                                      \
	if (prioq->data) allocator->deallocate(allocator->context, prioq->data);                                      \
	prioq->data = new_data;                                                                                       \
	prioq->capacity = capacity;                                                                                   \
	return 0;                                                                                                     \
}                                                                                                                     \
                                                                                                                      \
int PREFIX##_enqueue(PREFIX##_priority_queue* prioq, TYPE value) {                                                    \
	if (!prioq) return 1;                                                                                         \
                                                                                                                      \
	if (PREFIX##_internal_grow(prioq)) return 1;                                                                  \
                                                                                                                      \
	prioq->data[prioq->size] = value;                                                                             \
	prioq->size++;                                                                                                \
                                                                                                                      \
	size_t i = prioq->size - 1;                                                                                   \
	while (i > 0) {                                                                                               \
		size_t parent = PREFIX##_internal_parent(i);                                                          \
		if (!prioq->comparator(prioq->comparator_context, &prioq->data[i], &prioq->data[parent])) break;      \
		TYPE temp = prioq->data[parent];                                                                      \
		prioq->data[parent] = prioq->data[i];                                                                 \
		prioq->data[i] = temp;                                                                                \
		i = parent;                                                                                           \
	}                                                                                                             \
                                                                                                                      \
	return 0;                                                                                                     \
}                                                                                                                     \
                                                                                                                      \
int PREFIX##_dequeue(PREFIX##_priority_queue* prioq, TYPE* out) {                                                     \
	if (!prioq) return 1;                                                                                         \
	if (prioq->size == 0) return 1;                                                                               \
                                                                                                                      \
	if (out) *out = prioq->data[0];                                                                               \
	prioq->data[0] = prioq->data[--prioq->size];                                                                  \
                                                                                                                      \
	PREFIX##_internal_heapify(prioq, 0);                                                                          \
                                                                                                                      \
	return 0;                                                                                                     \
}                                                                                                                     \

#endif
