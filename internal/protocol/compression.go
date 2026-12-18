package protocol

import (
	"bytes"
	"encoding/binary"
)

const DictionaryLimit = 0x10400

func appendSize(b []byte, n int) []byte {
	if n < 15 {
		return b
	}
	n -= 15
	for n >= 255 {
		b = append(b, 255)
		n -= 255
	}
	return append(b, byte(n))
}

// Compress starts a new LZ4 stream for each flush, retaining history across its blocks.
func Compress(data, dict []byte) ([]byte, error) {
	blocks := max(1, (len(data)+MaxFrame-1)/MaxFrame)
	if len(data) > 0xffffff || 4+blocks*0x4052 > 0xffffff {
		return nil, ErrFrame
	}
	dict = dict[:min(len(dict), DictionaryLimit)]
	dict = dict[max(0, len(dict)-65536):]
	if len(dict) < 8 {
		dict = nil
	}
	buf := make([]byte, 0, len(dict)+len(data))
	buf = append(buf, dict...)
	buf = append(buf, data...)
	var positions [1 << 14]int
	hash := func(i int) uint32 { return (binary.LittleEndian.Uint32(buf[i:]) * 2654435761) >> 18 }
	for i := 0; i+4 <= len(dict); i += 3 {
		positions[hash(i)] = i + 1
	}
	out := []byte{0xef, 0, 0, 0}
	for block := 0; block < blocks; block++ {
		start := len(dict) + block*MaxFrame
		end := min(start+MaxFrame, len(buf))
		header := len(out)
		out = append(out, 0, 0)
		anchor := start
		for i := start; i+12 <= end; {
			h := hash(i)
			match := positions[h] - 1
			positions[h] = i + 1
			if match < 0 || i-match > 65535 || !bytes.Equal(buf[match:match+4], buf[i:i+4]) {
				i++
				continue
			}
			size := 4
			for i+size < end-5 && buf[match+size] == buf[i+size] {
				size++
			}
			literals := i - anchor
			out = append(out, byte(min(15, literals)<<4|min(15, size-4)))
			out = appendSize(out, literals)
			out = append(out, buf[anchor:i]...)
			out = binary.LittleEndian.AppendUint16(out, uint16(i-match))
			out = appendSize(out, size-4)
			i += size
			anchor = i
		}
		n := end - anchor
		out = append(out, byte(min(n, 15)<<4))
		out = appendSize(out, n)
		out = append(out, buf[anchor:end]...)
		size := len(out) - header - 2
		if size > 0x4050 {
			return nil, ErrFrame
		}
		binary.BigEndian.PutUint16(out[header:], uint16(size))
	}
	binary.BigEndian.PutUint32(out, 0xef000000|uint32(len(out)))
	return out, nil
}
