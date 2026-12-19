package app

import (
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/resource"
)

func TestHouseMasterSign(t *testing.T) {
	for _, mode := range []string{"sign", "cancel", "write", "busy", "full", "expired offer"} {
		t.Run(mode, func(t *testing.T) {
			s, v, _ := cardFixture(t, "")
			p := s.links[0]
			dir := t.TempDir()
			d := s.cfg.data
			s.cfg.setup.Numbers = map[string]int32{"housetime": 120}
			s.cfg.messages = map[int32]string{858: "sign %s", 878: "%d minutes", 885: "busy", 861: "empty", 887: "owner %s %s", 872: "%dm %ds", 867: "tenant %s"}
			v.login.State.Dir = 2
			v.login.State.HouseID = 1
			pet := &character.Pet{Fields: [73]int32{0: 3}}
			if !s.world.EditAssets(v.presence, &v.login, func(l *character.Login) bool {
				l.Items[9] = new(character.Item)
				l.Pets = map[int]*character.Pet{0: pet}
				return true
			}) {
				t.Fatal("assets")
			}
			v.login.House = map[int]*character.Item{0: {Fields: [79]int32{75: 3, 76: 4}}}
			v.login.HousePets = map[int]*character.Pet{0: {Fields: [73]int32{71: 4, 72: 5}}}
			d.Rooms = [][18]int32{{0: 1, 15: 10, 16: 11}, {0: 7, 1: 1, 7: 5, 8: 6, 15: 12, 16: 12}}
			for floor, id := range map[uint32]int32{11: 1, 12: 7} {
				d.Maps[resource.Location{Group: 3, Floor: floor}] = &resource.Map{Width: 20, Height: 20, HouseRoom: id}
			}
			d.NPCs = []resource.NPC{{Type: 18, Argument: "71|0,1,41,30|72|0,1,42,30|7|123|", Fields: [22]int32{6: 1, 7: 41, 8: 30, 9: 41, 10: 30, 20: 1}}}
			from := game.Cell{Map: 3, Floor: 11, X: 3, Y: 4}
			var moved []game.Handle[game.Object]
			for _, slot := range []int{9, 0} {
				h, ok := s.world.DropAsset(v.presence, &v.login, from, slot, slot == 0, 50, 0, func() bool { return true })
				if !ok {
					t.Fatal("drop", slot)
				}
				moved = append(moved, h)
			}
			at := time.Unix(50, 0)
			if s.world.SpawnNPCs(at, false, game.NPCFactory{HouseDirectory: dir}) != 1 {
				t.Fatal("spawn")
			}
			if mode == "busy" {
				if _, ok := s.world.DropGold(game.Cell{Map: 3, Floor: 12, X: 1, Y: 1}, 5, 50); !ok {
					t.Fatal("gold")
				}
			}
			offer := s.talkNPC(p, v, "", 1, false, at)
			if mode == "busy" {
				if !strings.Contains(offer, "busy") {
					t.Fatal(offer)
				}
				return
			}
			if !strings.HasPrefix(offer, strings.TrimSuffix(Numbers("BZ", 0, 12, 0), "\n")) || !strings.Contains(offer, "sign") {
				t.Fatal("offer", offer)
			}
			h := v.dialogue.object
			if mode == "write" {
				if err := os.Mkdir(filepath.Join(dir, "1_42_30"), 0700); err != nil {
					t.Fatal(err)
				}
			}
			if mode == "full" {
				for i := 1; i < 21; i++ {
					v.login.House[i] = new(character.Item)
				}
			}
			if mode == "expired offer" {
				v.login.State.HouseLimit = 55
			}
			r := gameplayRouter(s)
			send := func(button int32) string {
				status, out := r.route(p.entry, p.owner, []byte(Numbers("xD", 40, 30, 0, int32(h.Number()), button)), at)
				if status != handled {
					t.Fatal(status)
				}
				return string(out)
			}
			button := int32(4)
			if mode == "cancel" {
				button = 8
			}
			out := send(button)
			want := from
			if mode == "sign" {
				want = game.Cell{Map: 3, Floor: 12, X: 5, Y: 6}
			}
			for _, h := range moved {
				o, ok := s.world.Objects.Get(h)
				if !ok || !s.world.GroundActive(h) || o.Cell() != want || pet.Fields[4] != want.Floor || pet.Fields[5] != want.X || pet.Fields[6] != want.Y {
					t.Fatal("ground migration", o, want)
				}
			}
			o, _ := s.world.Objects.Get(h)
			m := d.Maps[resource.Location{Floor: 1}]
			if mode != "sign" {
				if out != "" || v.login.Items[8] == nil || v.login.State.HouseID != 1 || o.Cell().X != 41 || m.Objects[3041] != 71 || v.login.House[0].Fields[75] != 3 || v.login.HousePets[0].Fields[72] != 5 {
					t.Fatal("rollback", out, o)
				}
				return
			}
			c, err := resource.LoadContract(dir, 1, 42, 30)
			if err != nil || c.Expires != 170 || v.login.State.HouseID != 7 || v.login.State.HouseLimit != 170 || v.login.Items[8] != nil || len(v.presence.Items) != 0 || o.Cell().X != 42 || m.Objects[3041] != 0 || m.Objects[3042] != 72 || !strings.Contains(out, "owner") || !strings.HasPrefix(out, "rU 8") {
				t.Fatal("sign", err, c, out, o)
			}
			if v.login.House[0].Fields[75] != 5 || v.login.HousePets[0].Fields[72] != 6 || send(4) != "" {
				t.Fatal("migration or replay")
			}
			tick := func(sec int64) {
				t.Helper()
				if err := s.tickHouses(game.Tick{Game: time.Unix(sec, 0)}); err != nil {
					t.Fatal(err)
				}
			}
			tick(169)
			v.houseSave = new(game.HouseSave)
			tick(170)
			v.houseSave = nil
			tick(170)
			if v.login.State.HouseID != 7 {
				t.Fatal("expired during save or repeated second")
			}
			path := filepath.Join(dir, "1_42_30")
			if err := os.Rename(path, path+".saved"); err != nil {
				t.Fatal(err)
			}
			if err := os.Mkdir(path, 0700); err != nil {
				t.Fatal(err)
			}
			if err := os.WriteFile(filepath.Join(path, "block"), []byte("x"), 0600); err != nil {
				t.Fatal(err)
			}
			tick(171)
			for _, obj := range append(moved, h) {
				current, ok := s.world.Objects.Get(obj)
				if !ok || obj == h && current.Cell() != o.Cell() || obj != h && current.Cell() != want || v.login.State.HouseID != 7 {
					t.Fatal("expiry rollback", current)
				}
			}
			if err := os.Rename(path, path+".blocked"); err != nil {
				t.Fatal(err)
			}
			if err := os.Rename(path+".saved", path); err != nil {
				t.Fatal(err)
			}
			tick(172)
			o, _ = s.world.Objects.Get(h)
			if _, err := os.Stat(path); !os.IsNotExist(err) || v.login.State.HouseID != 1 || v.login.State.HouseLimit != 0 || o.Cell().X != 41 || m.Objects[3041] != 71 || m.Objects[3042] != 0 {
				t.Fatal("expiry", err, o, v.login.State.HouseID)
			}
			for _, obj := range moved {
				current, ok := s.world.Objects.Get(obj)
				if !ok || current.Cell().Floor != 11 || pet.Fields[4] != 11 {
					t.Fatal("expiry migration", current)
				}
			}
		})
	}
}
