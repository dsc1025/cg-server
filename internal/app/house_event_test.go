package app

import (
	"testing"
	"time"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/resource"
)

func TestHouseWarpEvents(t *testing.T) {
	for _, mode := range []string{"private", "shared", "expired", "wrong room", "overflow", "bad exit", "walk", "walk independent"} {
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
			case "walk":
				arg = "0|7|"
			case "walk independent":
				r[1] = 1
				floor = 30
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
			if mode == "walk" || mode == "walk independent" {
				outside.SetWalkable(41, 30, 1)
				m.SetWalkable(15, 16, 1)
				m.SetWalkable(16, 16, 1)
				step := func(dir string, want game.Cell, event uint16) {
					t.Helper()
					v.walk.commands = dir
					s.advanceWalk(p, v, at)
					if cell(p) != want {
						t.Fatal("map changed before pg", cell(p), want)
					}
					region, err := s.region([6]int32{want.Map, want.Floor, want.X, want.Y, want.X + 1, want.Y + 1})
					if err != nil || len(region.layers[2]) != 1 || region.layers[2][0]&0xff != event {
						t.Fatal("door event", want, region.layers[2], err)
					}
					at = at.Add(250 * time.Millisecond)
				}
				step("c", game.Cell{Floor: 1, X: 41, Y: 30}, 11)
				check(11, 41, 30, 8, 1)
				inside := game.Cell{Map: 3, Floor: int32(floor), X: 15, Y: 16}
				if cell(p) != inside {
					t.Fatal("entry", cell(p))
				}
				step("c", game.Cell{Map: 3, Floor: int32(floor), X: 16, Y: 16}, 0)
				step("g", inside, 10)
				check(10, 15, 16, 8, 1)
				if cell(p) != (game.Cell{Floor: 1, X: 40, Y: 30}) {
					t.Fatal("exit", cell(p))
				}
				return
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

func TestHouseRentalCharge(t *testing.T) {
	s, _ := visibilityServer(t)
	p := s.links[0]
	v := s.observer(p)
	d := s.cfg.data
	d.Rooms = [][18]int32{{0: 2, 7: 4, 8: 8, 9: 6, 10: 2, 15: 30, 16: 31}}
	d.Maps[resource.Location{Group: 3, Floor: 31}] = &resource.Map{HouseRoom: 2, Width: 16, Height: 16}
	a := &v.login.State
	a.Gold = 3000
	run := func(action string) string {
		r := eventRun{server: s, p: p, v: v, now: time.Unix(50, 0)}
		r.run(&eventScript{lines: []string{"AddGold -1500", "# lease", action}}, 4)
		return r.out.String()
	}
	if run("SetHouse 9,14") != "" || a.Gold != 3000 || a.HouseID != 0 {
		t.Fatal("failed lease charged")
	}
	if run("SetHouse 2,14") == "" || a.Gold != 1500 || a.HouseID != 2 || a.HouseLimit != 50+14*86400 {
		t.Fatal("lease", a.Gold, a.HouseID, a.HouseLimit)
	}
	if run("SetHouseLimit +14") == "" || a.Gold != 0 || a.HouseLimit != 50+28*86400 {
		t.Fatal("renew", a.Gold, a.HouseLimit)
	}
	c := game.Cell{Map: 3, Floor: 31, X: 4, Y: 8}
	if !s.world.CanPlaceHouse(v.presence, &v.login, c, 50, nil) || s.world.CanPlaceHouse(v.presence, &v.login, c, a.HouseLimit, nil) {
		t.Fatal("placement lease check")
	}
	v.login.House = make(map[int]*character.Item)
	for i := range 6 {
		v.login.House[i] = new(character.Item)
	}
	pet := new(character.Pet)
	pet.Fields[0] = 3
	if s.world.CanPlaceHouse(v.presence, &v.login, c, 50, nil) || !s.world.CanPlaceHouse(v.presence, &v.login, c, 50, pet) {
		t.Fatal("item capacity")
	}
	v.login.HousePets = map[int]*character.Pet{0: {}, 1: {}}
	if s.world.CanPlaceHouse(v.presence, &v.login, c, 50, pet) {
		t.Fatal("pet capacity")
	}
}
