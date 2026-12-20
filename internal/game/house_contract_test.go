package game

import (
	"math"
	"os"
	"path/filepath"
	"testing"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
)

func TestHouseContractLifecycle(t *testing.T) {
	dir := filepath.Join(t.TempDir(), "house")
	h := &houseSign{dir: dir, room: 9, cells: [2]Cell{1: {0, 22, 3, 4}}}
	a := character.State{CDKey: "a", Registration: 5, Name: "甲", HouseLimit: 100}
	pool, _ := NewSlots[NPC](0, 1)
	pool.Acquire(NPC{house: h})
	w := World{npcs: pool}
	read := func(want resource.HouseContract) {
		t.Helper()
		got, err := resource.LoadContract(dir, 22, 3, 4)
		if err != nil || got != want || h.contract != want || a.HouseLimit != want.Expires {
			t.Fatal(got, err, h.contract, a.HouseLimit)
		}
	}
	if h.sign(&a, -1, 10, nil) || h.sign(&a, 100, 0, nil) || h.sign(&a, math.MaxInt32, 1, nil) || !h.canSign(math.MaxInt32-1, 1) {
		t.Fatal("sign bounds")
	}
	if !h.sign(&a, 100, 10, nil) || a.HouseID != 9 || h.active != 1 || h.sign(&a, 111, 10, nil) {
		t.Fatal("sign")
	}
	c := resource.HouseContract{Account: "a", Character: "甲", Registration: 5, Identifier: "a_100", Expires: 110}
	read(c)
	for _, tc := range []struct {
		text string
		want int32
	}{{"+1", 86510}, {"-1", 110}, {"2", 172920}, {"-2", 120}} {
		if !w.SetHouseLimit(&a, 120, tc.text) {
			t.Fatal(tc)
		}
		c.Expires = tc.want
		read(c)
	}
	for _, bad := range []string{"", "+", "--1", "-1", "1d", "+24856", "2147483648"} {
		if w.SetHouseLimit(&a, 120, bad) {
			t.Fatal(bad)
		}
		read(c)
	}
	other := a
	other.Registration++
	if !w.HouseEntryAllowed(&a, 9, 119) || w.HouseEntryAllowed(&a, 9, 120) || w.HouseEntryAllowed(&other, 9, 119) {
		t.Fatal("entry lease")
	}
	if !w.SetHouseLimit(&other, 120, "+1") || other.HouseLimit != 86520 || h.expire(&other, 120) {
		t.Fatal("other registration")
	}
	read(c)
	h.dir = t.TempDir()
	badPath := filepath.Join(h.dir, "22_3_4")
	if err := os.Mkdir(badPath, 0700); err != nil {
		t.Fatal(err)
	}
	if w.SetHouseLimit(&a, 120, "+1") || h.expire(&a, 120) {
		t.Fatal("contract directory treated as file")
	}
	if info, err := os.Stat(badPath); err != nil || !info.IsDir() {
		t.Fatal("directory removed")
	}
	read(c)
	h.dir = dir
	if h.expire(&a, 119) || !h.expire(&a, 120) || h.active != 0 || a.HouseID != 1 || a.HouseLimit != 0 || h.expire(&a, 120) {
		t.Fatal("expiry")
	}
	if _, err := resource.LoadContract(dir, 22, 3, 4); !os.IsNotExist(err) {
		t.Fatal(err)
	}
}
