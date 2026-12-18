package app

import (
	"github.com/dsc1025/cg-server/internal/protocol"
	"testing"
	"time"
)

func TestClientFlagMapping(t *testing.T) {
	s, p, _ := setupActor(t)
	s.route.handlers["client_flags"] = s.clientFlags
	v := s.saves.players[p.entry.ID]
	v.lock.Key = p.owner
	a := &v.login.State
	a.WhichType = 1
	for bit := 0; bit < 32; bit++ {
		a.DataFlags1 = 0xffffffff
		in := int32(1) << bit
		status, out := s.route.route(p.entry, p.owner, []byte("dcMv\x17"+protocol.Number(in)+" \n"), time.Now())
		expected := uint32(0xfffffb07) | map[int]uint32{0: 8, 2: 16, 3: 32, 4: 64, 5: 128, 6: 1024}[bit]
		if status != handled || string(out) != Numbers("SkBD", in) || a.DataFlags1 != expected {
			t.Fatal(bit, a.DataFlags1, string(out))
		}
		if got := a.EntryFlags(); got != in&0x49 || a.DataFlags1 != expected&^0xd2 {
			t.Fatal(bit, got)
		}
	}
	a.DataFlags1 = 0xffffffff
	_, out := s.route.route(p.entry, p.owner, []byte("dcMv\n"), time.Now())
	if string(out) != "SkBD 0 \n" || a.DataFlags1 != 0xfffffb07 {
		t.Fatal(string(out), a.DataFlags1)
	}
}
