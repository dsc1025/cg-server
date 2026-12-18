package protocol

import (
	"bytes"
	"encoding/binary"
	"testing"
)

func clientPacket(key *[16]byte, line, first, second string) []byte {
	used := len(line) + 1
	n := (used + 9) &^ 7
	b := make([]byte, n+2)
	binary.LittleEndian.PutUint16(b, uint16(n))
	body := b[2:]
	body[0] = 1
	copy(body[1:], line)
	opcode(body[1:], first, second, false)
	binary.LittleEndian.PutUint16(body[n-2:], uint16(used))
	old := *key
	copy(key[:], body[:used])
	crypt(body, old, false)
	return b
}
func TestWire(t *testing.T) {
	var w Wire
	key := initialReceive()
	a := clientPacket(&key, "JFVf login p a x\n", defaultFirst, defaultSecond)
	b := clientPacket(&key, "ABCD x\n", defaultFirst, defaultSecond)
	c := clientPacket(&key, "ABCD y\n", "a", "p")
	for i := range a {
		if _, n, e := w.Next(a[:i]); n != 0 || e != nil {
			t.Fatal(i)
		}
	}
	all := bytes.Join([][]byte{a, b, c}, nil)
	for i, want := range []string{"JFVf login p a x\n", "ABCD x\n", "ABCD y\n"} {
		p, n, e := w.Next(all)
		if e != nil || string(p) != want {
			t.Fatal(i, e)
		}
		all = all[n:]
		if i == 0 {
			if w.account != "a" || w.password != "p" {
				t.Fatal("wrong key fields")
			}
			w.Authorize(len(b))
		}
	}
	for _, v := range [][]byte{{0, 0}, {7, 0}, {8, 65}, make([]byte, 10)} {
		if _, _, e := w.Next(v); e == nil {
			t.Fatal("bad frame")
		}
	}
	line := append(bytes.Repeat([]byte{'A'}, MaxFrame-3), '\n')
	before := w.tx
	out, e := w.Encode(line)
	if e != nil || len(out) != MaxFrame+2 {
		t.Fatal(e)
	}
	body := bytes.Clone(out[2:])
	crypt(body, before, true)
	if int(binary.LittleEndian.Uint16(out)) != MaxFrame || int(binary.LittleEndian.Uint16(body[MaxFrame-2:])) != len(line) {
		t.Fatal("length fields")
	}
	opcode(body, "a", "p", true)
	if !bytes.Equal(body[:len(line)], line) {
		t.Fatal("long payload mismatch")
	}
	if _, e = w.Encode(append([]byte{'A'}, line...)); e == nil {
		t.Fatal("long line")
	}
}

func TestWireVectors(t *testing.T) {
	block := make([]byte, 8)
	crypt(block, [16]byte{}, false)
	if !bytes.Equal(block, []byte{0x0a, 0x3a, 0xea, 0x41, 0x40, 0xa9, 0xba, 0x94}) {
		t.Fatal("block vector")
	}
	var w Wire
	key := initialReceive()
	if _, _, e := w.Next(clientPacket(&key, "JFVf login p a\n", defaultFirst, defaultSecond)); e == nil {
		t.Fatal("missing field separator")
	}
	key = initialReceive()
	a := clientPacket(&key, "RegisterInfo \n", defaultFirst, defaultSecond)
	if _, n, e := w.Next(a); e != nil || n != len(a) || !w.Registration() {
		t.Fatal("registration")
	}
	if _, _, e := w.Next(a); e == nil {
		t.Fatal("second registration")
	}
}
