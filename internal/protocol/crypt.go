package protocol

import "encoding/binary"

const defaultFirst = "uCYPWdjs"
const defaultSecond = "MsItMVhgbWP"

func mix(v, a, b, sum uint32) uint32 { return (v<<4 + a) ^ (v>>5 + b) ^ (sum + v) }
func crypt(data []byte, key [16]byte, decrypt bool) {
	le := binary.LittleEndian
	a, b, c, d := le.Uint32(key[:]), le.Uint32(key[4:]), le.Uint32(key[8:]), le.Uint32(key[12:])
	delta := uint32(0x9e3779b9)
	for len(data) > 0 {
		x, y := le.Uint32(data), le.Uint32(data[4:])
		old := x
		if decrypt {
			sum := delta * 32
			for range 32 {
				y -= mix(x, c, d, sum)
				x -= mix(y, a, b, sum)
				sum -= delta
			}
			b = old
		} else {
			var sum uint32
			for range 32 {
				sum += delta
				x += mix(y, a, b, sum)
				y += mix(x, c, d, sum)
			}
			b = x
		}
		le.PutUint32(data, x)
		le.PutUint32(data[4:], y)
		data = data[8:]
	}
}
func opcode(p []byte, first, second string, decode bool) {
	if first == "" || second == "" {
		first = (first + "\x00")[:1]
		second = (second + "\x00")[:1]
	}
	for i, ch := range p {
		if ch == ' ' || ch == '\n' || ch == 0 {
			break
		}
		a := int(int8(first[(56+i)%len(first)]))&0xbbcc + i
		b := int(int8(second[(84+i)%len(second)]))&0xcab + i
		var shift int
		switch (a + b) & 3 {
		case 0:
			shift = a & b & i
		case 1:
			shift = (a ^ b) | i
		case 2:
			shift = a*b + i
		case 3:
			shift = (a | b) ^ i
		}
		shift = min(shift&7, 6)
		v := int(ch)
		if (a&2 == 0) != decode {
			v += shift
			if v >= 123 || v > 90 && v < 97 {
				v -= 26
			}
		} else {
			v -= shift
			if v < 65 || v > 90 && v < 97 {
				v += 26
			}
		}
		p[i] = byte(v)
	}
}
