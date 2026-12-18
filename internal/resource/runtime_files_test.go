package resource

import (
	"bytes"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

func TestRuntimeFiles(t *testing.T) {
	dir := t.TempDir()
	s := Sources{Path: func(key string) string { return filepath.Join(dir, key) }}
	k := DungeonKey{8, 4}
	loc := Location{1, 3}
	d := Data{Dungeons: newActive(2), Maps: Maps{loc: &Map{ID: 3, Name: "地图", Width: 1, Height: 1, Tiles: []uint16{500}, Objects: []uint16{257}, DungeonID: 8, Sequence: 4}}}
	d.Areas = []Area{{Name: "base"}, {Name: "mine", Fields: [33]int32{4: 1}}}
	npc := "warp\t门\t1\t8\t4" + strings.Repeat("\t0", 19) + "\t传送"
	enc := "8\t4\t1\t3\t9\t8\t3\t2\t1\t2\t5\t0\t-1\t0"
	if !d.Dungeons.Publish(k, DungeonRows{NPC: []string{npc}, Encounters: []string{enc}}) {
		t.Fatal("publish")
	}
	if err := d.FlushRuntime(s); err != nil {
		t.Fatal(err)
	}
	read := func(key string) []byte {
		b, e := os.ReadFile(s.Path(key))
		if e != nil {
			t.Fatal(e)
		}
		return b
	}
	if !bytes.HasPrefix(read("dungeonencountfile"), []byte("8\t4\t1\t3\t3\t2\t9\t8\t")) {
		t.Fatal("rectangle")
	}
	if err := d.SaveDungeonMap(dir, 3); err != nil {
		t.Fatal(err)
	}
	m, err := ParseMap(1, read("1_3"))
	if err != nil || m.Name != "地图" || m.Tiles[0] != 500 || m.Objects[0] != 257 || !bytes.Equal(m.Tail, []byte{0, 8, 0, 4}) {
		t.Fatal(m, err)
	}
	restart := Data{Dungeons: newActive(2), files: map[string][]byte{"houseroomfile": []byte("1\t1\t-1")}}
	for _, key := range []string{"dungeonnpcfile", "tech_areafile"} {
		if err := restart.read(key, s.Path(key)); err != nil {
			t.Fatal(err)
		}
	}
	if err := restart.loadAux(s); err != nil || len(restart.Areas) != 1 || restart.Areas[0].Name != "mine" || restart.FindMap(loc) != nil || len(restart.NPCs) != 0 {
		t.Fatal(err, restart.Areas)
	}
	restart.Areas[0].Name = "changed"
	if err := restart.FlushRuntime(s); err != nil || !bytes.HasPrefix(read("tech_areafile"), []byte("changed")) {
		t.Fatal(err)
	}
	old := read("dungeonnpcfile")
	if !bytes.HasPrefix(old, []byte("Warp\t门")) {
		t.Fatal(string(old))
	}
	if !d.Dungeons.Publish(DungeonKey{1, 2}, DungeonRows{NPC: []string{"bad\tname\t1\t1\t2"}}) || d.FlushRuntime(s) == nil || !bytes.Equal(old, read("dungeonnpcfile")) {
		t.Fatal("invalid save")
	}
	d.Dungeons.Release(DungeonKey{1, 2})
	if err := d.SaveRuntime(Sources{Path: func(string) string { return s.Path("dungeonnpcfile") }}); err == nil {
		t.Fatal("alias")
	}

	d.Dungeons.Release(k)
	if d.FlushRuntime(s) != nil || len(read("dungeonnpcfile")) != 0 || len(read("dungeonencountfile")) != 0 {
		t.Fatal("release")
	}
}
func TestContractFiles(t *testing.T) {
	dir := t.TempDir()
	c := HouseContract{"account", "名称", "id", 1, 2}
	if e := c.Store(dir, 1, 2, 3); e != nil {
		t.Fatal(e)
	}
	bad := c
	bad.Identifier = "x\ny"
	if bad.Store(dir, 1, 2, 3) == nil {
		t.Fatal("invalid contract")
	}
	if got, e := LoadContract(dir, 1, 2, 3); e != nil || got != c {
		t.Fatal(got, e)
	}
	if replaceFile(dir, nil) == nil {
		t.Fatal("rename over directory")
	}
	if got, e := LoadContract(dir, 1, 2, 3); e != nil || got != c {
		t.Fatal(got, e)
	}
}
