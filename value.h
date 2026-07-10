/* value.h — runtime values (tagged union, §5). */
#ifndef VALUE_H
#define VALUE_H

typedef enum { VAL_INT, VAL_STRING, VAL_BOOL } ValueType;

typedef struct {
    ValueType type;
    union {
        long  i;   /* VAL_INT           */
        char *s;   /* VAL_STRING (heap) */
        int   b;   /* VAL_BOOL (0/1)    */
    } as;
} Value;

static inline Value val_int(long i)   { Value v; v.type = VAL_INT;    v.as.i = i; return v; }
static inline Value val_str(char *s)  { Value v; v.type = VAL_STRING; v.as.s = s; return v; }
static inline Value val_bool(int b)   { Value v; v.type = VAL_BOOL;   v.as.b = b ? 1 : 0; return v; }

#endif /* VALUE_H */
