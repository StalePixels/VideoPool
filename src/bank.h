/* Arrays in a 16K bank.
 *
 * WORKAROUND(z88dk bank-array-integer-range): the plain forms are
 *     static type name[size];
 *     static const type name[] = { ... };
 * An array in a bank makes z80asm warn "integer range" where the code takes the high
 * byte of its address. Through a pointer it does not. */
#ifndef BANK_H
#define BANK_H

#define BANK_ARRAY(type, name, size) \
    static type name##_room[size]; \
    static type *name = name##_room

/* After  static const type name_room[] = { ... }; */
#define BANK_TABLE(type, name) static const type *name = name##_room

#endif
