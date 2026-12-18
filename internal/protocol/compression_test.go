package protocol

import (
	"bytes"
	"encoding/binary"
	"testing"
)

func expand(t *testing.T, b, dict []byte) []byte {
	t.Helper()
	if b[0] != 0xef || int(binary.BigEndian.Uint32(b)&0xffffff) != len(b) {
		t.Fatal("header")
	}
	history := bytes.Clone(dict)
	for b = b[4:]; len(b) > 0; {
		n := int(binary.BigEndian.Uint16(b))
		part := b[2 : 2+n]
		b = b[n+2:]
		length := func(v int) int {
			if v == 15 {
				for {
					x := part[0]
					part = part[1:]
					v += int(x)
					if x < 255 {
						break
					}
				}
			}
			return v
		}
		for len(part) > 0 {
			token := part[0]
			part = part[1:]
			l := length(int(token >> 4))
			history = append(history, part[:l]...)
			part = part[l:]
			if len(part) == 0 {
				break
			}
			off := int(binary.LittleEndian.Uint16(part))
			part = part[2:]
			for range 4 + length(int(token&15)) {
				history = append(history, history[len(history)-off])
			}
		}
	}
	return history[len(dict):]
}
func TestCompression(t *testing.T) {
	var s Stream
	s.Append([]byte("XCN"))
	if b, e := s.Next(); e != nil || b != nil {
		t.Fatal("partial")
	}
	s.Append([]byte("Y \nOr a\nOr b\n"))
	for _, want := range []string{"Or a\n", "Or b\n"} {
		if b, e := s.Next(); e != nil || string(b) != want {
			t.Fatal(e)
		}
	}
	dict := bytes.Repeat([]byte("abc"), 128)
	for _, n := range []int{63, 64, MaxFrame, MaxFrame*2 + 97} {
		data := bytes.Repeat([]byte("abc"), n/3+1)[:n]
		b, e := s.Encode(data, dict, false)
		if e != nil {
			t.Fatal(e)
		}
		if n >= 64 {
			b = expand(t, b, dict)
		}
		if !bytes.Equal(data, b) {
			t.Fatal(n)
		}
	}
	var fresh Stream
	if b, _ := fresh.Encode(dict, nil, false); !bytes.Equal(b, dict) {
		t.Fatal("leaked negotiation")
	}
	v, e := Compress(dict, []byte{0xff})
	if e != nil || !bytes.Equal(expand(t, v, nil), dict) {
		t.Fatal("short dictionary")
	}
}

func TestDictionaryHistory(t *testing.T) {
	dict := make([]byte, MaxFrame)
	var x uint32 = 17
	for i := range dict {
		x = x*1664525 + 1013904223
		dict[i] = byte(x >> 24)
	}
	b, e := Compress(dict, dict)
	if e != nil || len(b) >= len(dict) || !bytes.Equal(expand(t, b, dict), dict) {
		t.Fatal("dictionary not used")
	}
	damaged := bytes.Clone(dict)
	for i := range damaged {
		damaged[i] ^= 255
	}
	if bytes.Equal(expand(t, b, damaged), dict) {
		t.Fatal("wrong dictionary unexpectedly decoded")
	}
	data := bytes.Repeat(dict, 2)
	b, e = Compress(data, nil)
	if e != nil || len(b) >= len(dict)+1000 || !bytes.Equal(expand(t, b, nil), data) {
		t.Fatal("missing previous block")
	}
	b, e = Compress([]byte("abc"), nil)
	if e != nil || !bytes.Equal(b, []byte{0xef, 0, 0, 10, 0, 4, 0x30, 'a', 'b', 'c'}) {
		t.Fatal("literal vector")
	}
}
