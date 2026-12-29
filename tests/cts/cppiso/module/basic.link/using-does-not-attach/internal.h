// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

#ifdef __cplusplus
extern "C" {
#endif
typedef struct internal_s internal;
typedef struct { internal* in; } stream;
int init(stream*);
#ifdef __cplusplus
}
#endif
