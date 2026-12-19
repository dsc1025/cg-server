package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/resource"
	"strings"
	"testing"
	"time"
)

func TestPetMailRuntime(t *testing.T) {
	for _, scenario := range []string{"success", "full", "drop", "vanish", "offline", "blocked", "wrong name", "guild", "no attachment", "queue full", "wall clock", "center", "no card"} {
		t.Run(scenario, func(t *testing.T) {
			s, v, _ := cardFixture(t, "")
			p, q := s.links[0], s.links[1]
			w := s.observer(q)
			s.cfg.setup.Numbers = map[string]int32{"petnum": 1}
			s.cfg.messages = map[int32]string{1304: "send %s", 1305: "%s %s", 1307: "full %s", 1303: "back %s", 1302: "fail %s"}
			s.cfg.data.Skills.TechIndex = map[int32]int{8900: 0}
			for _, floor := range []uint32{888, 1539} {
				s.cfg.data.Maps[resource.Location{Floor: floor}] = &resource.Map{Width: 60, Height: 60, Extension: []byte{1}}
			}
			s.itemRoll = func(lo, hi int) int {
				if lo <= 0 && hi >= 0 {
					return 0
				}
				return lo
			}
			pet := &character.Pet{Fields: [73]int32{0: 3, 1: 100, 8: 5}, Skills: [10]int32{8900}, Text: [5]string{"邮差"}}
			if !s.world.EditAssets(v.presence, &v.login, func(l *character.Login) bool { l.Pets = map[int]*character.Pet{0: pet}; return true }) {
				t.Fatal("pet")
			}
			item := v.login.Items[8]
			item.Fields[54] = 1
			item.Text[0] = "附件"
			itemID, petID := v.presence.Items[0], v.presence.Pets[0]
			v.bundle.SetContact(v.lock.Key, 0, makeContact(w, 1))
			w.bundle.SetContact(w.lock.Key, 4, makeContact(v, 1))
			w.login.State.ItemLimit = 9
			w.login.Items = make([]*character.Item, 9)
			op, attach := "rMsv", "8"
			switch scenario {
			case "guild":
				op = "PfqV"
				v.login.State.GuildID, w.login.State.GuildID = 1, 1
				v.login.State.Sequence = 1
			case "no attachment":
				attach = "-1"
			case "queue full":
				s.cfg.setup.Numbers["petnum"] = 0
			case "full", "drop", "vanish":
				w.login.State.ItemLimit = 8
			case "blocked":
				s.cfg.data.MailImpossible = resource.MailRules{{0, 0, 1}}
			case "wrong name":
				w.login.State.Name = "other"
			}
			at := time.Unix(0, 0)
			if scenario == "wall clock" {
				at = time.Date(2026, 1, 2, 3, 4, 5, 0, time.Local)
			}
			if scenario == "no card" {
				w.bundle.Contacts = nil
			}
			if scenario == "center" {
				s.cfg.data.Maps[resource.Location{Floor: 11032}] = s.cfg.data.Maps[resource.Location{Floor: 1}]
				q.recipient.Scene.Floor, w.login.State.Floor = 11032, 11032
				if !s.world.Objects.Move(w.presence.Object, cell(q)) {
					t.Fatal("move")
				}
			}
			r := router{handlers: map[string]handler{"pet_mail": s.receivePetMail}}
			send := func() string {
				status, out := r.route(p.entry, p.owner, []byte(op+" 0 0 "+attach+" hi 2 \n"), at)
				if status != handled {
					t.Fatal(status)
				}
				return string(out)
			}
			if scenario == "queue full" {
				if send() != "" || v.login.Items[8] != item || v.login.Pets[0] != pet || len(s.petMail) != 0 {
					t.Fatal("reject")
				}
				return
			}
			item.Fields[54] = 0
			if attach != "-1" && (send() != "" || v.login.Pets[0] != pet || v.login.Items[8] != item || len(s.petMail) != 0) {
				t.Fatal("forbidden attachment")
			}
			item.Fields[54] = 1
			if got := send(); !strings.Contains(got, "send") || send() != "" || len(s.petMail) != 1 || v.login.Pets[0] != nil || pet.Fields[56] != 2 {
				t.Fatal("dispatch", got)
			}
			h := s.petMail[0].object
			if scenario == "no attachment" {
				if v.login.Items[8] != item {
					t.Fatal("item")
				}
			} else if v.login.Items[8] != nil || s.world.MailAttachment(h) != item {
				t.Fatal("ownership")
			}
			tick := func(sec int, mode int32) {
				t.Helper()
				if err := s.tickPetMail(game.Tick{Wall: at.Add(time.Duration(sec) * time.Second)}); err != nil || pet.Fields[56] != mode {
					t.Fatal(sec, pet.Fields[56], mode, err)
				}
			}
			if err := s.tickPetMail(game.Tick{Wall: at.Add(time.Hour), Draining: true}); err != nil || pet.Fields[56] != 2 {
				t.Fatal("drain")
			}
			if scenario == "wall clock" {
				tick(4, 2)
				tick(5, 3)
				if w.login.Items[8] != item || pet.Fields[64] != 1 {
					t.Fatal("initial idle timer")
				}
				return
			}
			tick(5, 2)
			if scenario == "center" {
				tick(10, 7)
				if _, ok := s.world.Item(itemID); ok || s.world.MailAttachment(h) != nil || pet.Fields[4] != 1539 {
					t.Fatal("center item")
				}
				return
			}
			if scenario == "offline" || scenario == "blocked" || scenario == "wrong name" {
				if scenario == "offline" {
					p.entry.Closing = true
					q.entry.Closing = true
				}
				tick(35, 2)
				tick(40, 4)
				tick(41, 5)
				if scenario == "offline" {
					tick(18041, 5)
					tick(18046, 6)
					if len(s.world.GroundObjects()) != 2 || w.login.Items[8] != nil {
						t.Fatal("timeout")
					}
					p.entry.Closing = false
				} else {
					tick(46, 6)
					if v.login.Items[8] != item {
						t.Fatal("return")
					}
				}
			} else {
				tick(10, 3)
				tick(20, 3)
				tick(25, 4)
				if scenario == "drop" || scenario == "vanish" {
					v.login.State.ItemLimit = 8
				}
				if scenario == "vanish" {
					item.Fields[53] = 1
				}
				tick(26, 4)
				tick(27, 4)
				tick(28, 4)
				for i := 29; i < 36; i++ {
					tick(i, 4)
				}
				tick(36, 6)
				switch scenario {
				case "full", "no card":
					if v.login.Items[8] != item || v.presence.Items[0] != itemID {
						t.Fatal("full")
					}
				case "drop":
					if len(s.world.GroundObjects()) != 2 || pet.Fields[65] != 2 {
						t.Fatal("drop")
					}
				case "vanish":
					if _, ok := s.world.Item(itemID); ok || pet.Fields[65] != 1 {
						t.Fatal("vanish")
					}
				case "no attachment":
					if v.login.Items[8] != item {
						t.Fatal("without attachment")
					}
				default:
					if w.login.Items[8] != item || w.presence.Items[0] != itemID || pet.Fields[64] != 1 {
						t.Fatal("delivered")
					}
				}
			}
			if s.world.MailAttachment(h) != nil {
				t.Fatal("retained item")
			}
			if scenario == "success" {
				tick(1836, 6)
				tick(1841, 7)
				tick(606641, 7)
				tick(606646, 7)
				if _, ok := s.world.Pet(petID); ok || len(s.petMail) != 0 {
					t.Fatal("center expiry")
				}
				return
			}
			if _, ok := s.world.PickAsset(v.presence, &v.login, h, 0, func() bool { return true }); !ok || v.presence.Pets[0] != petID {
				t.Fatal("pickup")
			}
			tick(30000, 0)
			if len(s.petMail) != 0 {
				t.Fatal("watch retained")
			}
		})
	}
}
