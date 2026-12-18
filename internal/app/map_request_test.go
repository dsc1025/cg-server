package app

import (
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/resource"
	"testing"
	"time"
)

func TestMapProtocol(t *testing.T) {
	s, p, _ := setupActor(t)
	d := new(resource.Data)
	m := &resource.Map{Width: 60, Height: 60, Tiles: make([]uint16, 3600), Objects: make([]uint16, 3600)}
	for i := range m.Tiles {
		m.Tiles[i] = 1
	}
	d.Maps = resource.Maps{{Floor: 1}: m}
	s.cfg.data = d
	w, err := game.NewWorld(d, game.Capacity{Connections: 1, Pets: 1, Objects: 4, Items: 1, Battles: 1})
	if err != nil {
		t.Fatal(err)
	}
	s.world = w
	s.route.handlers["map"] = s.mapRequest
	v := s.saves.players[p.entry.ID]
	v.lock.Key = p.owner
	a := &v.login.State
	a.Floor, a.X, a.Y = 1, 1, 1
	request := func(line, want string) {
		t.Helper()
		status, data := s.route.route(p.entry, p.owner, []byte(line), time.Now())
		if status != handled || string(data) != want {
			t.Fatal(line, status, string(data))
		}
	}
	m.Tiles[0] = 0
	m.Objects[1] = 62
	w.Objects.Add(game.Object{Fields: [12]int32{4, 0, 0, 0, 0, 1}})
	request("UUN 0 1 -1 -1 2 1 \n", "aBS 0 1 0 0 2 1 0,1|,10|a, \n")
	request("UUN 0 1 0 0 p 1 \n", "")
	request("UUN 0 1 -m 0 o 1 \n", "")
	request("UUN 0 1 -2 -2 -1 -1 \n", "aBS 0 1 0 0 0 0  \n")
	request("UUN 0 2 0 0 1 1 \n", "")
	if p.entry.Closing {
		t.Fatal("single mismatch")
	}
	if got, e := s.cellPacket(game.Cell{Floor: 1}); e != nil || got != "aBS 0 1 0 0 1 1 0||a \n" {
		t.Fatal(got, e)
	}
	if layerChecksum([]uint16{1}) != 35411 || layerChecksum([]uint16{0x1234, 0xabcd}) != 29683 {
		t.Fatal("CRC")
	}
	c := game.Cell{Floor: 1, X: 20, Y: 20}
	expected := Numbers("jmb", 0, 1, 34, 7, 35, 35, 8926, 0, 0) + Numbers("jmb", 0, 1, 7, 34, 35, 35, 8926, 0, 0)
	if got, e := s.projected(c, 21, 21); e != nil || got != expected {
		t.Fatal(got, e)
	}
	if got, e := s.projected(c, 33, 20); e != nil || got != "" {
		t.Fatal(got, e)
	}
	a.X, a.Y = 21, 21
	request("UUN 0 1 y 7 z 8 \n", "aBS 0 1 y 7 z 8 1|| \n")
	request("UUN 1 2 0 0 1 1 \n", "")
	if !p.entry.Closing {
		t.Fatal("both map and floor differ")
	}
}
