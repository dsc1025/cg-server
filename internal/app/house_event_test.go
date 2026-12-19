package app

import (
	"testing"
	"time"

	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/resource"
)

func TestHouseWarpEvents(t *testing.T) {
	for _, mode := range []string{"private", "shared", "expired", "wrong room", "overflow", "bad exit"} {
		t.Run(mode, func(t *testing.T) {
			s, _ := visibilityServer(t)
			d := s.cfg.data
			p := s.links[0]
			v := s.observer(p)
			at := time.Unix(50, 0)
			r := [18]int32{0: 7, 4: 1, 5: 40, 6: 30, 7: 15, 8: 16, 15: 30, 16: 31}
			arg := "1|7|"
			floor := uint32(31)
			v.login.State.HouseID, v.login.State.HouseLimit = 7, 51
			switch mode {
			case "shared":
				r[1] = 1
				floor = 30
				arg = "0|7|"
				v.login.State.HouseID = 0
			case "expired":
				v.login.State.HouseLimit = 50
			case "overflow":
				r[16] = 30
			}
			d.Rooms = [][18]int32{r}
			m := &resource.Map{HouseRoom: 7, Width: 32, Height: 32, Tiles: make([]uint16, 1024), Objects: make([]uint16, 1024)}
			if mode == "wrong room" {
				m.HouseRoom = 8
			}
			if mode != "bad exit" {
				m.Tiles[16*32+15] = 0x735
			}
			d.Maps[resource.Location{Group: 3, Floor: floor}] = m
			outside := d.Maps[resource.Location{Floor: 1}]
			outside.Tiles, outside.Objects = make([]uint16, 10000), make([]uint16, 10000)
			d.NPCs = []resource.NPC{{Type: 39, Argument: arg, Fields: [22]int32{6: 1, 7: 41, 8: 30, 9: 41, 10: 30, 20: 1}}}
			if s.world.SpawnNPCs(at, false, game.NPCFactory{}) != 1 {
				t.Fatal("spawn")
			}
			route := gameplayRouter(s)
			check := func(id, x, y, dir, want int32) {
				t.Helper()
				status, out := route.route(p.entry, p.owner, []byte(Numbers("pg", id, 13, x, y, dir)), at)
				if status != handled || string(out) != Numbers("EZ", 13, want) {
					t.Fatal(id, status, string(out), cell(p))
				}
			}
			if mode == "expired" || mode == "wrong room" || mode == "overflow" {
				check(11, 40, 30, 2, 0)
				if cell(p).Map != 0 {
					t.Fatal("entered")
				}
				return
			}
			check(11, 40, 30, 2, 1)
			if cell(p) != (game.Cell{Map: 3, Floor: int32(floor), X: 15, Y: 16}) {
				t.Fatal(cell(p))
			}
			if mode == "bad exit" {
				check(10, 15, 16, 8, 0)
				return
			}
			check(10, 15, 16, 8, 1)
			if cell(p) != (game.Cell{Floor: 1, X: 40, Y: 30}) {
				t.Fatal(cell(p))
			}
		})
	}
}
