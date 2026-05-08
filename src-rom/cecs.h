#ifndef CECS_H
#define CECS_H

/*
 * cecs.h - a tiny, dependency-free ECS for C99 games.
 *
 * Usage:
 *
 *     #include "cecs.h"
 *
 *     In exactly one .c file:
 *
 *     #define CECS_IMPLEMENTATION
 *     #include "cecs.h"
 *
 * Override capacities before including this file when targeting small systems:
 *
 *     #define CECS_MAX_ENTITIES 32
 *     #define CECS_COMPONENT_STORAGE_BYTES 512
 *     #define CECS_IMPLEMENTATION
 *     #include "cecs.h"
 */

#include <stddef.h>
#include <stdint.h>

#ifndef CECS_MAX_ENTITIES
#define CECS_MAX_ENTITIES 128u
#endif

#ifndef CECS_MAX_COMPONENTS
#define CECS_MAX_COMPONENTS 32u
#endif

#ifndef CECS_MAX_RESOURCES
#define CECS_MAX_RESOURCES 16u
#endif

#ifndef CECS_MAX_SYSTEMS
#define CECS_MAX_SYSTEMS 32u
#endif

#ifndef CECS_MAX_QUERY_COMPONENTS
#define CECS_MAX_QUERY_COMPONENTS 8u
#endif

#ifndef CECS_COMPONENT_STORAGE_BYTES
#define CECS_COMPONENT_STORAGE_BYTES 8192u
#endif

#ifndef CECS_RESOURCE_STORAGE_BYTES
#define CECS_RESOURCE_STORAGE_BYTES 512u
#endif

#ifndef CECS_ENABLE_RESOURCES
#define CECS_ENABLE_RESOURCES 1u
#endif

#ifndef CECS_ENABLE_CONST_GET
#define CECS_ENABLE_CONST_GET 1u
#endif

#ifndef CECS_ENABLE_REMOVE
#define CECS_ENABLE_REMOVE 1u
#endif

#ifndef CECS_ENABLE_QUERY_EACH
#define CECS_ENABLE_QUERY_EACH 1u
#endif

#ifndef CECS_ENABLE_SCHEDULES
#define CECS_ENABLE_SCHEDULES 1u
#endif

#ifndef CECS_ENABLE_REGISTER_TYPES
#define CECS_ENABLE_REGISTER_TYPES 1u
#endif

#ifndef CECS_ENABLE_LIVE_COUNT
#define CECS_ENABLE_LIVE_COUNT 1u
#endif

#if CECS_MAX_COMPONENTS > 32u
#error "cecs supports at most 32 component types because entity masks are uint32_t"
#endif

#if CECS_MAX_ENTITIES == 0u
#error "cecs requires CECS_MAX_ENTITIES to be greater than 0"
#endif

#if CECS_MAX_ENTITIES > 65534u
#error "cecs supports at most 65534 entities because entity slots are uint16_t"
#endif

#if CECS_MAX_COMPONENTS == 0u
#error "cecs requires CECS_MAX_COMPONENTS to be greater than 0"
#endif

#if CECS_MAX_RESOURCES == 0u
#error "cecs requires CECS_MAX_RESOURCES to be greater than 0"
#endif

#if CECS_MAX_RESOURCES > 255u
#error "cecs supports at most 255 resources because resource ids are uint8_t"
#endif

#if CECS_MAX_SYSTEMS > 255u
#error "cecs supports at most 255 systems because schedule counts are uint8_t"
#endif

#if CECS_MAX_QUERY_COMPONENTS == 0u
#error "cecs requires CECS_MAX_QUERY_COMPONENTS to be greater than 0"
#endif

#if CECS_MAX_QUERY_COMPONENTS > CECS_MAX_COMPONENTS
#error "cecs query component capacity cannot exceed CECS_MAX_COMPONENTS"
#endif

#if CECS_COMPONENT_STORAGE_BYTES == 0u
#error "cecs requires CECS_COMPONENT_STORAGE_BYTES to be greater than 0"
#endif

#if CECS_RESOURCE_STORAGE_BYTES == 0u
#error "cecs requires CECS_RESOURCE_STORAGE_BYTES to be greater than 0"
#endif

#ifndef CECS_ALIGNOF
#if defined(__STDC_VERSION__) && (__STDC_VERSION__ >= 201112L)
#define CECS_ALIGNOF(Type) ((uint16_t)_Alignof(Type))
#elif defined(__GNUC__) || defined(__clang__)
#define CECS_ALIGNOF(Type) ((uint16_t)__alignof__(Type))
#else
#define CECS_ALIGNOF(Type) ((uint16_t)1u)
#endif
#endif

#define CECS_INVALID_SLOT ((uint16_t)0xffffu)
#define CECS_INVALID_COMPONENT ((cecs_component_id)0xffu)
#define CECS_INVALID_RESOURCE ((cecs_resource_id)0xffu)

#define CECS_ARRAY_COUNT(Array) (sizeof(Array) / sizeof((Array)[0]))

#define CECS_COMPONENT_ID(Type) Type##_component_id
#define CECS_COMPONENT_DECLARE(Type) cecs_component_id CECS_COMPONENT_ID(Type) = CECS_INVALID_COMPONENT
#define CECS_COMPONENT_EXTERN(Type) extern cecs_component_id CECS_COMPONENT_ID(Type)
#define CECS_COMPONENT(World, Type) \
    (CECS_COMPONENT_ID(Type) = cecs_component_register((World), (uint16_t)sizeof(Type), CECS_ALIGNOF(Type)))
#define CECS_ADD(World, Entity, Type, ValuePtr) \
    cecs_add((World), (Entity), CECS_COMPONENT_ID(Type), (ValuePtr))
#define CECS_GET(World, Entity, Type) \
    ((Type *)cecs_get((World), (Entity), CECS_COMPONENT_ID(Type)))
#define CECS_HAS(World, Entity, Type) \
    cecs_has((World), (Entity), CECS_COMPONENT_ID(Type))
#define CECS_REMOVE(World, Entity, Type) \
    cecs_remove((World), (Entity), CECS_COMPONENT_ID(Type))
#define CECS_QUERY_GET(Query, Type) \
    ((Type *)cecs_query_get((Query), CECS_COMPONENT_ID(Type)))
#define CECS_QUERY_COMPONENT(Components, Index, Type) \
    ((Type *)((Components)[(Index)]))

#define CECS_RESOURCE_ID(Type) Type##_resource_id
#define CECS_RESOURCE_DECLARE(Type) cecs_resource_id CECS_RESOURCE_ID(Type) = CECS_INVALID_RESOURCE
#define CECS_RESOURCE_EXTERN(Type) extern cecs_resource_id CECS_RESOURCE_ID(Type)
#define CECS_RESOURCE(World, Type) \
    (CECS_RESOURCE_ID(Type) = cecs_resource_register((World), (uint16_t)sizeof(Type), CECS_ALIGNOF(Type)))
#define CECS_RESOURCE_SET(World, Type, ValuePtr) \
    cecs_resource_set((World), CECS_RESOURCE_ID(Type), (ValuePtr))
#define CECS_RESOURCE_GET(World, Type) \
    ((Type *)cecs_resource_get((World), CECS_RESOURCE_ID(Type)))

#define CECS_COMPONENT_TYPE(Type) \
    { CECS_TYPE_COMPONENT, (uint16_t)sizeof(Type), CECS_ALIGNOF(Type), &CECS_COMPONENT_ID(Type) }
#define CECS_RESOURCE_TYPE(Type) \
    { CECS_TYPE_RESOURCE, (uint16_t)sizeof(Type), CECS_ALIGNOF(Type), &CECS_RESOURCE_ID(Type) }
#define CECS_REGISTER_TYPES(World, Types) \
    cecs_register_types((World), (Types), (uint8_t)CECS_ARRAY_COUNT(Types))

enum {
    CECS_OK = 0,
    CECS_ERR_FULL = -1,
    CECS_ERR_INVALID = -2,
    CECS_ERR_DEAD = -3,
    CECS_ERR_STORAGE = -4
};

typedef uint8_t cecs_component_id;
typedef uint8_t cecs_resource_id;

typedef enum cecs_type_kind {
    CECS_TYPE_COMPONENT = 1,
    CECS_TYPE_RESOURCE = 2
} cecs_type_kind;

typedef struct cecs_entity {
    uint16_t slot;
    uint16_t generation;
} cecs_entity;

typedef struct cecs_type_registration {
    cecs_type_kind kind;
    uint16_t size;
    uint16_t align;
    uint8_t *out_id;
} cecs_type_registration;

typedef struct cecs_arena {
    uint32_t capacity;
    uint32_t used;
} cecs_arena;

typedef struct cecs_storage_desc {
    uint8_t used;
    uint16_t size;
    uint16_t align;
    uint16_t stride;
    uint32_t offset;
} cecs_storage_desc;

typedef cecs_storage_desc cecs_component_desc;
typedef cecs_storage_desc cecs_resource_desc;

typedef union cecs_component_storage {
    uint8_t bytes[CECS_COMPONENT_STORAGE_BYTES];
    void *as_ptr;
    long as_long;
    double as_double;
} cecs_component_storage;

typedef union cecs_resource_storage {
    uint8_t bytes[CECS_RESOURCE_STORAGE_BYTES];
    void *as_ptr;
    long as_long;
    double as_double;
} cecs_resource_storage;

typedef struct cecs_world {
    uint8_t alive[CECS_MAX_ENTITIES];
    uint16_t generations[CECS_MAX_ENTITIES];
    uint32_t masks[CECS_MAX_ENTITIES];
    uint16_t live_count;
    uint16_t free_head;
    uint16_t free_next[CECS_MAX_ENTITIES];

    uint8_t component_count;
    cecs_arena component_arena;
    cecs_component_desc components[CECS_MAX_COMPONENTS];
    cecs_component_storage component_storage;

    uint8_t resource_count;
    cecs_arena resource_arena;
    cecs_resource_desc resources[CECS_MAX_RESOURCES];
    cecs_resource_storage resource_storage;
} cecs_world;

/*
 * Queries scan entity slots in ascending order. World mutations are allowed
 * during query callbacks: changes to slots already visited are not revisited,
 * and changes to slots not yet visited are observed when those slots are
 * reached. Nested queries keep independent cursors.
 */
typedef struct cecs_query {
    cecs_world *world;
    uint32_t include_mask;
    uint16_t next_slot;
    cecs_entity entity;
} cecs_query;

typedef void (*cecs_query_each_fn)(
    cecs_world *world,
    cecs_entity entity,
    void **components,
    void *ctx);

typedef void (*cecs_system_fn)(cecs_world *world, void *ctx);

typedef struct cecs_system {
    cecs_system_fn fn;
    void *ctx;
    uint8_t enabled;
} cecs_system;

typedef struct cecs_schedule {
    uint8_t count;
    cecs_system systems[CECS_MAX_SYSTEMS];
} cecs_schedule;

#ifdef __cplusplus
extern "C" {
#endif

cecs_entity cecs_entity_null(void);
uint8_t cecs_entity_is_null(cecs_entity entity);

void cecs_world_init(cecs_world *world);
#if CECS_ENABLE_LIVE_COUNT
uint16_t cecs_live_count(const cecs_world *world);
#endif

cecs_entity cecs_spawn(cecs_world *world);
int cecs_despawn(cecs_world *world, cecs_entity entity);
uint8_t cecs_is_alive(const cecs_world *world, cecs_entity entity);

cecs_component_id cecs_component_register(cecs_world *world, uint16_t size, uint16_t align);
int cecs_add(cecs_world *world, cecs_entity entity, cecs_component_id component, const void *value);
void *cecs_get(cecs_world *world, cecs_entity entity, cecs_component_id component);
const void *cecs_get_const(const cecs_world *world, cecs_entity entity, cecs_component_id component);
uint8_t cecs_has(const cecs_world *world, cecs_entity entity, cecs_component_id component);
int cecs_remove(cecs_world *world, cecs_entity entity, cecs_component_id component);

cecs_resource_id cecs_resource_register(cecs_world *world, uint16_t size, uint16_t align);
int cecs_resource_set(cecs_world *world, cecs_resource_id resource, const void *value);
void *cecs_resource_get(cecs_world *world, cecs_resource_id resource);
const void *cecs_resource_get_const(const cecs_world *world, cecs_resource_id resource);

#if CECS_ENABLE_REGISTER_TYPES
int cecs_register_type(cecs_world *world, const cecs_type_registration *type);
int cecs_register_types(cecs_world *world, const cecs_type_registration *types, uint8_t count);
#endif

void cecs_query_init(cecs_query *query, cecs_world *world);
int cecs_query_require(cecs_query *query, cecs_component_id component);
uint8_t cecs_query_next(cecs_query *query);
void *cecs_query_get(cecs_query *query, cecs_component_id component);

int cecs_query_each(
    cecs_world *world,
    const cecs_component_id *components,
    uint8_t component_count,
    cecs_query_each_fn fn,
    void *ctx);

void cecs_schedule_init(cecs_schedule *schedule);
int cecs_schedule_add(cecs_schedule *schedule, cecs_system_fn fn, void *ctx);
uint8_t cecs_schedule_count(const cecs_schedule *schedule);
int cecs_schedule_enable(cecs_schedule *schedule, uint8_t index, uint8_t enabled);
uint8_t cecs_schedule_is_enabled(const cecs_schedule *schedule, uint8_t index);
uint8_t cecs_schedule_run(cecs_schedule *schedule, cecs_world *world);

#ifdef __cplusplus
}
#endif

#endif /* CECS_H */

#ifdef CECS_IMPLEMENTATION
#ifndef CECS_IMPLEMENTATION_ONCE
#define CECS_IMPLEMENTATION_ONCE

#include <string.h>

static int cecs_align_forward_u32(uint32_t value, uint16_t align, uint32_t *out_value) {
    uint32_t add;
    uint32_t remainder;
    if (out_value == NULL) return CECS_ERR_INVALID;
    if (align <= 1u) {
        *out_value = value;
        return CECS_OK;
    }
    remainder = value % (uint32_t)align;
    if (remainder == 0u) {
        *out_value = value;
        return CECS_OK;
    }
    add = (uint32_t)align - remainder;
    if (value > (UINT32_MAX - add)) return CECS_ERR_STORAGE;
    *out_value = value + add;
    return CECS_OK;
}

static int cecs_stride_for(uint16_t size, uint16_t align, uint16_t *out_stride) {
    uint32_t stride;
    if (out_stride == NULL) return CECS_ERR_INVALID;
    if (cecs_align_forward_u32((uint32_t)size, align, &stride) != CECS_OK) return CECS_ERR_STORAGE;
    if (stride > (uint32_t)UINT16_MAX) return CECS_ERR_STORAGE;
    *out_stride = (uint16_t)stride;
    return CECS_OK;
}

static void cecs_arena_init(cecs_arena *arena, uint32_t capacity) {
    if (arena == NULL) return;
    arena->capacity = capacity;
    arena->used = 0u;
}

static int cecs_arena_reserve(cecs_arena *arena, uint32_t size, uint16_t align, uint32_t *out_offset) {
    uint32_t offset;
    if (arena == NULL || out_offset == NULL) return CECS_ERR_INVALID;
    if (size == 0u) return CECS_ERR_INVALID;
    if (align == 0u) align = 1u;
    if (cecs_align_forward_u32(arena->used, align, &offset) != CECS_OK) return CECS_ERR_STORAGE;
    if (offset > arena->capacity) return CECS_ERR_STORAGE;
    if (size > (arena->capacity - offset)) return CECS_ERR_STORAGE;
    arena->used = offset + size;
    *out_offset = offset;
    return CECS_OK;
}

static void *cecs_arena_at(void *bytes, uint32_t offset) {
    return (void *)((uint8_t *)bytes + offset);
}

#if CECS_ENABLE_CONST_GET || CECS_ENABLE_RESOURCES
static const void *cecs_arena_at_const(const void *bytes, uint32_t offset) {
    return (const void *)((const uint8_t *)bytes + offset);
}
#endif

static uint8_t cecs_storage_desc_valid(
    const cecs_storage_desc *descs,
    uint8_t count,
    uint8_t max_count,
    uint8_t id) {
    if (descs == NULL) return 0u;
    if (id >= count) return 0u;
    if (id >= max_count) return 0u;
    return descs[id].used;
}

static uint8_t cecs_component_valid(const cecs_world *world, cecs_component_id component) {
    if (world == NULL) return 0u;
    return cecs_storage_desc_valid(world->components, world->component_count, (uint8_t)CECS_MAX_COMPONENTS, component);
}

#if CECS_ENABLE_RESOURCES
static uint8_t cecs_resource_valid(const cecs_world *world, cecs_resource_id resource) {
    if (world == NULL) return 0u;
    return cecs_storage_desc_valid(world->resources, world->resource_count, (uint8_t)CECS_MAX_RESOURCES, resource);
}
#endif

static uint32_t cecs_component_bit(cecs_component_id component) {
    return ((uint32_t)1u << (uint32_t)component);
}

static void *cecs_component_ptr(cecs_world *world, cecs_component_id component, uint16_t slot) {
    const cecs_component_desc *desc;
    desc = &world->components[component];
    return cecs_arena_at(
        world->component_storage.bytes,
        desc->offset + ((uint32_t)slot * (uint32_t)desc->stride));
}

#if CECS_ENABLE_CONST_GET
static const void *cecs_component_ptr_const(const cecs_world *world, cecs_component_id component, uint16_t slot) {
    const cecs_component_desc *desc;
    if (component >= CECS_MAX_COMPONENTS || slot >= CECS_MAX_ENTITIES) return NULL;
    desc = &world->components[component];
    return cecs_arena_at_const(
        world->component_storage.bytes,
        desc->offset + ((uint32_t)slot * (uint32_t)desc->stride));
}
#endif

#if CECS_ENABLE_RESOURCES
static void *cecs_resource_ptr(cecs_world *world, cecs_resource_id resource) {
    return cecs_arena_at(world->resource_storage.bytes, world->resources[resource].offset);
}

static const void *cecs_resource_ptr_const(const cecs_world *world, cecs_resource_id resource) {
    if (resource >= CECS_MAX_RESOURCES) return NULL;
    return cecs_arena_at_const(world->resource_storage.bytes, world->resources[resource].offset);
}
#endif

cecs_entity cecs_entity_null(void) {
    cecs_entity entity;
    entity.slot = CECS_INVALID_SLOT;
    entity.generation = 0u;
    return entity;
}

uint8_t cecs_entity_is_null(cecs_entity entity) {
    return (uint8_t)(entity.slot == CECS_INVALID_SLOT);
}

void cecs_world_init(cecs_world *world) {
    uint16_t i;
    if (world == NULL) return;
    memset(world, 0, sizeof(*world));
    cecs_arena_init(&world->component_arena, (uint32_t)CECS_COMPONENT_STORAGE_BYTES);
    cecs_arena_init(&world->resource_arena, (uint32_t)CECS_RESOURCE_STORAGE_BYTES);
    world->free_head = 0u;
    for (i = 0u; i < CECS_MAX_ENTITIES; i++) {
        world->generations[i] = 1u;
        world->free_next[i] = (uint16_t)(i + 1u);
    }
    world->free_next[CECS_MAX_ENTITIES - 1u] = CECS_INVALID_SLOT;
}

#if CECS_ENABLE_LIVE_COUNT
uint16_t cecs_live_count(const cecs_world *world) {
    if (world == NULL) return 0u;
    return world->live_count;
}
#endif

cecs_entity cecs_spawn(cecs_world *world) {
    uint16_t slot;
    cecs_entity entity;
    entity = cecs_entity_null();
    if (world == NULL) return entity;
    if (world->free_head == CECS_INVALID_SLOT) return entity;
    slot = world->free_head;
    world->free_head = world->free_next[slot];
    world->free_next[slot] = CECS_INVALID_SLOT;
    world->alive[slot] = 1u;
    world->masks[slot] = 0u;
    world->live_count++;
    entity.slot = slot;
    entity.generation = world->generations[slot];
    return entity;
}

uint8_t cecs_is_alive(const cecs_world *world, cecs_entity entity) {
    if (world == NULL) return 0u;
    if (entity.slot >= CECS_MAX_ENTITIES) return 0u;
    if (!world->alive[entity.slot]) return 0u;
    return (uint8_t)(world->generations[entity.slot] == entity.generation);
}

int cecs_despawn(cecs_world *world, cecs_entity entity) {
    cecs_component_id component;
    if (!cecs_is_alive(world, entity)) return CECS_ERR_DEAD;
    for (component = 0u; component < world->component_count; component++) {
        if (world->components[component].used) {
            memset(
                cecs_component_ptr(world, component, entity.slot),
                0,
                world->components[component].size);
        }
    }
    world->alive[entity.slot] = 0u;
    world->masks[entity.slot] = 0u;
    if (world->live_count) world->live_count--;
    world->generations[entity.slot]++;
    if (world->generations[entity.slot] == 0u) world->generations[entity.slot] = 1u;
    world->free_next[entity.slot] = world->free_head;
    world->free_head = entity.slot;
    return CECS_OK;
}

cecs_component_id cecs_component_register(cecs_world *world, uint16_t size, uint16_t align) {
    cecs_component_id id;
    uint16_t stride;
    uint32_t offset;
    uint32_t bytes_needed;
    if (world == NULL) return CECS_INVALID_COMPONENT;
    if (size == 0u) return CECS_INVALID_COMPONENT;
    if (world->component_count >= CECS_MAX_COMPONENTS) return CECS_INVALID_COMPONENT;
    if (align == 0u) align = 1u;
    if (cecs_stride_for(size, align, &stride) != CECS_OK) return CECS_INVALID_COMPONENT;
    bytes_needed = (uint32_t)stride * (uint32_t)CECS_MAX_ENTITIES;
    if (cecs_arena_reserve(&world->component_arena, bytes_needed, align, &offset) != CECS_OK) {
        return CECS_INVALID_COMPONENT;
    }
    id = world->component_count;
    world->components[id].used = 1u;
    world->components[id].size = size;
    world->components[id].align = align;
    world->components[id].stride = stride;
    world->components[id].offset = offset;
    world->component_count++;
    return id;
}

int cecs_add(cecs_world *world, cecs_entity entity, cecs_component_id component, const void *value) {
    void *target;
    if (!cecs_is_alive(world, entity)) return CECS_ERR_DEAD;
    if (!cecs_component_valid(world, component)) return CECS_ERR_INVALID;
    target = cecs_component_ptr(world, component, entity.slot);
    if (value != NULL) {
        memcpy(target, value, world->components[component].size);
    } else {
        memset(target, 0, world->components[component].size);
    }
    world->masks[entity.slot] |= cecs_component_bit(component);
    return CECS_OK;
}

void *cecs_get(cecs_world *world, cecs_entity entity, cecs_component_id component) {
    if (!cecs_has(world, entity, component)) return NULL;
    return cecs_component_ptr(world, component, entity.slot);
}

#if CECS_ENABLE_CONST_GET
const void *cecs_get_const(const cecs_world *world, cecs_entity entity, cecs_component_id component) {
    if (!cecs_has(world, entity, component)) return NULL;
    return cecs_component_ptr_const(world, component, entity.slot);
}
#endif

uint8_t cecs_has(const cecs_world *world, cecs_entity entity, cecs_component_id component) {
    if (!cecs_is_alive(world, entity)) return 0u;
    if (!cecs_component_valid(world, component)) return 0u;
    return (uint8_t)((world->masks[entity.slot] & cecs_component_bit(component)) != 0u);
}

#if CECS_ENABLE_REMOVE
int cecs_remove(cecs_world *world, cecs_entity entity, cecs_component_id component) {
    if (!cecs_is_alive(world, entity)) return CECS_ERR_DEAD;
    if (!cecs_component_valid(world, component)) return CECS_ERR_INVALID;
    if ((world->masks[entity.slot] & cecs_component_bit(component)) == 0u) return CECS_OK;
    world->masks[entity.slot] &= ~cecs_component_bit(component);
    memset(cecs_component_ptr(world, component, entity.slot), 0, world->components[component].size);
    return CECS_OK;
}
#endif

#if CECS_ENABLE_RESOURCES
cecs_resource_id cecs_resource_register(cecs_world *world, uint16_t size, uint16_t align) {
    cecs_resource_id id;
    uint32_t offset;
    if (world == NULL) return CECS_INVALID_RESOURCE;
    if (size == 0u) return CECS_INVALID_RESOURCE;
    if (world->resource_count >= CECS_MAX_RESOURCES) return CECS_INVALID_RESOURCE;
    if (align == 0u) align = 1u;
    if (cecs_arena_reserve(&world->resource_arena, (uint32_t)size, align, &offset) != CECS_OK) {
        return CECS_INVALID_RESOURCE;
    }
    id = world->resource_count;
    world->resources[id].used = 1u;
    world->resources[id].size = size;
    world->resources[id].align = align;
    world->resources[id].stride = size;
    world->resources[id].offset = offset;
    world->resource_count++;
    memset(cecs_resource_ptr(world, id), 0, size);
    return id;
}
#endif

#if CECS_ENABLE_REGISTER_TYPES
int cecs_register_type(cecs_world *world, const cecs_type_registration *type) {
    uint8_t id;
    if (world == NULL || type == NULL || type->out_id == NULL) return CECS_ERR_INVALID;
    if (type->size == 0u) return CECS_ERR_INVALID;
    if (type->kind == CECS_TYPE_COMPONENT) {
        if (world->component_count >= CECS_MAX_COMPONENTS) return CECS_ERR_FULL;
        id = cecs_component_register(world, type->size, type->align);
        if (id == CECS_INVALID_COMPONENT) return CECS_ERR_STORAGE;
        *type->out_id = id;
        return CECS_OK;
    }
    if (type->kind == CECS_TYPE_RESOURCE) {
#if CECS_ENABLE_RESOURCES
        if (world->resource_count >= CECS_MAX_RESOURCES) return CECS_ERR_FULL;
        id = cecs_resource_register(world, type->size, type->align);
        if (id == CECS_INVALID_RESOURCE) return CECS_ERR_STORAGE;
        *type->out_id = id;
        return CECS_OK;
#else
        return CECS_ERR_INVALID;
#endif
    }
    return CECS_ERR_INVALID;
}

int cecs_register_types(cecs_world *world, const cecs_type_registration *types, uint8_t count) {
    uint8_t i;
    if (world == NULL) return CECS_ERR_INVALID;
    if (count == 0u) return CECS_OK;
    if (types == NULL) return CECS_ERR_INVALID;
    for (i = 0u; i < count; i++) {
        int status;
        status = cecs_register_type(world, &types[i]);
        if (status != CECS_OK) return status;
    }
    return CECS_OK;
}
#endif

#if CECS_ENABLE_RESOURCES
int cecs_resource_set(cecs_world *world, cecs_resource_id resource, const void *value) {
    void *target;
    if (!cecs_resource_valid(world, resource)) return CECS_ERR_INVALID;
    target = cecs_resource_ptr(world, resource);
    if (value != NULL) {
        memcpy(target, value, world->resources[resource].size);
    } else {
        memset(target, 0, world->resources[resource].size);
    }
    return CECS_OK;
}

void *cecs_resource_get(cecs_world *world, cecs_resource_id resource) {
    if (!cecs_resource_valid(world, resource)) return NULL;
    return cecs_resource_ptr(world, resource);
}

const void *cecs_resource_get_const(const cecs_world *world, cecs_resource_id resource) {
    if (!cecs_resource_valid(world, resource)) return NULL;
    return cecs_resource_ptr_const(world, resource);
}
#endif

void cecs_query_init(cecs_query *query, cecs_world *world) {
    if (query == NULL) return;
    query->world = world;
    query->include_mask = 0u;
    query->next_slot = 0u;
    query->entity = cecs_entity_null();
}

int cecs_query_require(cecs_query *query, cecs_component_id component) {
    if (query == NULL) return CECS_ERR_INVALID;
    if (!cecs_component_valid(query->world, component)) return CECS_ERR_INVALID;
    query->include_mask |= cecs_component_bit(component);
    return CECS_OK;
}

uint8_t cecs_query_next(cecs_query *query) {
    cecs_world *world;
    if (query == NULL) return 0u;
    world = query->world;
    if (world == NULL) return 0u;
    while (query->next_slot < CECS_MAX_ENTITIES) {
        uint16_t slot;
        slot = query->next_slot;
        query->next_slot++;
        if (!world->alive[slot]) continue;
        if ((world->masks[slot] & query->include_mask) != query->include_mask) continue;
        query->entity.slot = slot;
        query->entity.generation = world->generations[slot];
        return 1u;
    }
    query->entity = cecs_entity_null();
    return 0u;
}

void *cecs_query_get(cecs_query *query, cecs_component_id component) {
    if (query == NULL) return NULL;
    if (cecs_entity_is_null(query->entity)) return NULL;
    return cecs_get(query->world, query->entity, component);
}

#if CECS_ENABLE_QUERY_EACH
int cecs_query_each(
    cecs_world *world,
    const cecs_component_id *components,
    uint8_t component_count,
    cecs_query_each_fn fn,
    void *ctx) {
    cecs_query query;
    void *component_ptrs[CECS_MAX_QUERY_COMPONENTS];
    uint8_t i;
    if (world == NULL || components == NULL || fn == NULL) return CECS_ERR_INVALID;
    if (component_count == 0u || component_count > CECS_MAX_QUERY_COMPONENTS) return CECS_ERR_INVALID;
    cecs_query_init(&query, world);
    for (i = 0u; i < component_count; i++) {
        if (cecs_query_require(&query, components[i]) != CECS_OK) return CECS_ERR_INVALID;
    }
    while (cecs_query_next(&query)) {
        for (i = 0u; i < component_count; i++) {
            component_ptrs[i] = cecs_query_get(&query, components[i]);
        }
        fn(world, query.entity, component_ptrs, ctx);
    }
    return CECS_OK;
}
#endif

#if CECS_ENABLE_SCHEDULES
void cecs_schedule_init(cecs_schedule *schedule) {
    if (schedule == NULL) return;
    memset(schedule, 0, sizeof(*schedule));
}

int cecs_schedule_add(cecs_schedule *schedule, cecs_system_fn fn, void *ctx) {
    if (schedule == NULL || fn == NULL) return CECS_ERR_INVALID;
    if (schedule->count >= CECS_MAX_SYSTEMS) return CECS_ERR_FULL;
    schedule->systems[schedule->count].fn = fn;
    schedule->systems[schedule->count].ctx = ctx;
    schedule->systems[schedule->count].enabled = 1u;
    schedule->count++;
    return CECS_OK;
}

uint8_t cecs_schedule_count(const cecs_schedule *schedule) {
    if (schedule == NULL) return 0u;
    return schedule->count;
}

int cecs_schedule_enable(cecs_schedule *schedule, uint8_t index, uint8_t enabled) {
    if (schedule == NULL) return CECS_ERR_INVALID;
    if (index >= schedule->count) return CECS_ERR_INVALID;
    schedule->systems[index].enabled = (uint8_t)(enabled != 0u);
    return CECS_OK;
}

uint8_t cecs_schedule_is_enabled(const cecs_schedule *schedule, uint8_t index) {
    if (schedule == NULL) return 0u;
    if (index >= schedule->count) return 0u;
    return schedule->systems[index].enabled;
}

uint8_t cecs_schedule_run(cecs_schedule *schedule, cecs_world *world) {
    uint8_t i;
    uint8_t ran;
    if (schedule == NULL || world == NULL) return 0u;
    ran = 0u;
    for (i = 0u; i < schedule->count; i++) {
        if (schedule->systems[i].fn != NULL && schedule->systems[i].enabled) {
            schedule->systems[i].fn(world, schedule->systems[i].ctx);
            ran++;
        }
    }
    return ran;
}
#endif

#endif /* CECS_IMPLEMENTATION_ONCE */
#endif /* CECS_IMPLEMENTATION */
