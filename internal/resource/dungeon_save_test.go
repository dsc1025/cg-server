package resource

import (
	"bytes"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

func TestDungeonMapBytes(t *testing.T) {
	dir := t.TempDir()
	loc := Location{Group: 1, Floor: 0x1234}
	m := &Map{ID: loc.Floor, Width: 2, Height: 2, Name: strings.Repeat("屋", 10) + "界", DungeonID: 0x12345, Sequence: 0x2abcd,
		Tiles: []uint16{0x1234, 0x5678, 0x9abc, 0xdef0}, Objects: []uint16{0xfffe, 0x0102, 0, 65535}, Extension: []byte{1}, Collision: []uint16{1, 2, 3, 4}, Tail: []byte{7, 8}}
	d := Data{Maps: Maps{loc: m}, Dungeons: newActive(1)}
	path := filepath.Join(dir, "1_4660")
	if d.SaveDungeonMap(dir, m.ID) != ErrMap {
		t.Fatal("inactive")
	}
	if !d.Dungeons.Publish(DungeonKey{m.DungeonID, m.Sequence}, DungeonRows{}) {
		t.Fatal("publish")
	}
	if err := d.SaveDungeonMap(dir, m.ID); err != nil {
		t.Fatal(err)
	}
	want := []byte("LS2MAP\x12\x34" + strings.Repeat("屋", 10) + "\x00\x00\x00\x02\x00\x02")
	want = append(want, 0x12, 0x34, 0x56, 0x78, 0x9a, 0xbc, 0xde, 0xf0, 0xff, 0xfe, 1, 2, 0, 0, 255, 255, 0x23, 0x45, 0xab, 0xcd)
	verify := func() {
		t.Helper()
		got, err := os.ReadFile(path)
		if err != nil || !bytes.Equal(got, want) {
			t.Fatalf("bytes %x want %x err %v", got, want, err)
		}
	}
	verify()
	m.Objects = m.Objects[:3]
	if d.SaveDungeonMap(dir, m.ID) != ErrMap {
		t.Fatal("invalid layer")
	}
	verify()
	m.Objects = m.Objects[:4]
	m.Name = strings.Repeat("屋", 10) + "\xe7"
	if err := d.SaveDungeonMap(dir, m.ID); err != nil {
		t.Fatal(err)
	}
	verify()
	bad := t.TempDir()
	if err := os.Mkdir(filepath.Join(bad, "1_4660"), 0700); err != nil {
		t.Fatal(err)
	}
	if err := d.SaveDungeonMap(bad, m.ID); err == nil {
		t.Fatal("replace directory")
	}
	entries, err := os.ReadDir(bad)
	if err != nil || len(entries) != 1 || !entries[0].IsDir() {
		t.Fatal("partial file", entries, err)
	}
}
