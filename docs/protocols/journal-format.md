# Journal format

All multibyte fields are written least-significant byte first. The file header is four
32-bit unsigned integers: magic `0x504d5453`, format version `1`, canonical payload size
`44`, and reserved value `0`.

Each record is a 32-bit payload length, a 32-bit CRC32C, and the payload. CRC32C uses the
Castagnoli reflected polynomial `0x82f63b78`, initial value `0xffffffff`, and final XOR
`0xffffffff`.

The current reader checks the magic and each record's length and checksum. It does not
validate the header version, payload-size field or reserved field. A short header or
incomplete record is counted as truncated bytes. A checksum mismatch increments the
corruption count and the reader skips that record; it does not search for a new record
boundary.

`JournalWriter::sync()` calls `ofstream::flush()`. It does not call an OS durability
primitive such as `fsync` or `FlushFileBuffers`; successful append is not a durability
guarantee.
