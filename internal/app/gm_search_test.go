package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/resource"
	"io"
	"testing"
	"time"
)

func TestGMBoxRate(t *testing.T) {
	s, _, send := gmFixture(t)
	cat := &resource.Items{Index: map[int32]int{42: 0}, Templates: []resource.Template{{Fields: [79]int32{11: 2}, Text: [13]string{"石"}}}}
	s.cfg.data.Items = cat
	cat.Buckets[4][0] = []int32{11}
	cat.Buckets[4][1] = []int32{42}
	cat.Buckets[4][2] = []int32{43}
	check := func(args, want string) {
		t.Helper()
		if got := send("[boxrate " + args + "]"); got != textPacket("Zd", want) {
			t.Fatal(args, got, want)
		}
	}
	check("42 2 1", "ID 42 (石) Rank 2. 5/10; TYPE 1.639%; 1/2 (50.0000%); FinalRate 0.409836%")
	check("42 1 1", "The Rank is 2 Over 1")
	check("42 3 6", "GM command failed: usage: [boxrate item_id rank party].")
	check("43 3 1", "GM command failed: item unavailable.")
	cat.Buckets[4][1] = nil
	check("42 2 1", "Not In Box")
	cat.Buckets[0][1] = []int32{42}
	check("42 31 5", "ID 42 (石) Rank 2. 9/10; TYPE 16.393%; 1/1 (100.0000%); FinalRate 14.754099%")
}
func TestGMWorldSearch(t *testing.T) {
	s, clients := visibilityServer(t)
	p := s.links[0]
	v := s.observer(p)
	v.login.State.Debugger = 1
	d := s.cfg.data
	check := func(cmd, summary string, rows ...string) {
		t.Helper()
		out, ok := s.gmCommand(p, v, request{}, cmd)
		if !ok || out != textPacket("Zd", summary) {
			t.Fatal(cmd, out)
		}
		want := ""
		for _, row := range rows {
			want += textPacket("Zd", row)
		}
		s.sendSelection(p, []byte("end\n"))
		want += "end\n"
		buf := make([]byte, len(want))
		if _, err := io.ReadFull(clients[0], buf); err != nil || string(buf) != want {
			t.Fatalf("%s got %q want %q err %v", cmd, buf, want, err)
		}
	}
	m := d.Maps[resource.Location{Floor: 1}]
	m.Tiles, m.Objects = make([]uint16, 10000), make([]uint16, 10000)
	m.Tiles[302], m.Objects[302] = 8, 9
	place := func(floor, id int32, name string) game.Handle[game.Object] {
		h, ok := s.world.PlaceBox(game.Cell{Floor: floor, X: 2, Y: 3}, &character.Item{Fields: [79]int32{0: id, 3: 27}, Text: [13]string{name}}, 0)
		if !ok {
			t.Fatal("place")
		}
		return h
	}
	h := place(1, 18003, "白")
	place(2, 18004, "黑")
	white, black := "(白)(0:1:2:3) tile:8 obj:9", "(黑)(0:2:2:3) tile:8 obj:9"
	check("boxsearch", "Find Num = 1", "box search ", white)
	check("boxsearch all", "Find Num = 2", "all box search ", white, black)
	check("boxsearch black", "Find Num = 1", "black box search ", black)
	if !s.world.ReleaseGround(h) {
		t.Fatal("release")
	}
	check("boxsearch white", "Find Num = 0", "white box search ")
	for i, kind := range []int{0, 8, 8} {
		x := int32(i + 3)
		d.NPCs = append(d.NPCs, resource.NPC{Type: kind, Name: []string{"门", "店", "其他"}[i], Argument: "0|1|4|4", Fields: [22]int32{6: 1 + int32(i/2), 7: x, 8: 3, 9: x, 10: 3, 20: 1}})
	}
	if n := s.world.SpawnNPCs(time.Unix(10, 0), false, game.NPCFactory{}); n != 3 {
		t.Fatal(n)
	}
	check("warpsearch", "1 warps found.", "warp search ", "(门)(0:1:3:3)")
	check("npcsearch", "1 NPCs found.", "npc search ", "(店)(0:1:4:3)")
	check("npcsearch x", "GM command failed: unexpected arguments.")
}
