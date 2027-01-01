#ifndef RFOUNDRY_US_SAME_GEO_H
#define RFOUNDRY_US_SAME_GEO_H
#include <stdint.h>
#include <stddef.h>
typedef struct { uint8_t x, y; } same_geo_pt_t;
typedef struct { uint32_t fips5; char name[20]; int16_t min_lon, max_lon, min_lat, max_lat; uint32_t pt_offset; uint16_t pt_count; } same_geo_entry_t;
const same_geo_entry_t *same_geo_lookup_fips(const char *fips6);
const same_geo_pt_t *same_geo_points(const same_geo_entry_t *entry);
const char *same_geo_unpack_name(const same_geo_entry_t *entry, char *buf, size_t cap);
#endif
