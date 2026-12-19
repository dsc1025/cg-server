package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/resource"
	"time"
)

type battleHandle = game.Handle[game.BattleRuntime]

func (s *server) reserveBattle(p *link, kind int, now time.Time) (battleHandle, bool) {
	if s.draining {
		return battleHandle{}, false
	}
	v := s.observer(p)
	if v == nil || v.walk.battle || v.battle != (battleHandle{}) || kind < 1 || kind > 3 {
		return battleHandle{}, false
	}
	h, ok := s.world.AcquireBattle(int32(now.Unix()), s.itemRoll)
	if !ok {
		return battleHandle{}, false
	}
	b, _ := s.world.Battle(h)
	b.Microseconds = int32(now.Nanosecond() / 1000)
	b.Type, b.Initiator = kind, v.presence.Actor.Number()
	if kind != 3 {
		s.world.BindBattleResources(h, s.petFactory, s.luckRoll)
	}
	if kind == 1 {
		b.SideKind[1] = 1
		b.Markers[0] = -1
	}
	return h, true
}

func (s *server) watchBattle(p *link, observed battleHandle, now time.Time) (battleHandle, bool) {
	h, ok := s.reserveBattle(p, 3, now)
	if !ok {
		return battleHandle{}, false
	}
	if !s.world.LinkWatcher(h, observed) || s.enterBattleParty(h, p, 0) != 0 {
		s.releaseBattle(h)
		return battleHandle{}, false
	}
	return h, true
}

func (s *server) joinBattle(h battleHandle, p *link, side int) int {
	b, ok := s.world.Battle(h)
	if !ok || b.AbortPending {
		return 2
	}
	v := s.observer(p)
	if v == nil {
		return 6
	}
	if v.walk.battle || v.battle != (battleHandle{}) {
		return 9
	}
	if b.Type == 3 && side != 0 {
		return 5
	}
	if side < 0 || side > 1 {
		return 6
	}
	before := b.Roster[side]
	slot, code := b.Insert(side, 0, game.BattleActor{Number: v.presence.Actor.Number(), Player: &v.login, Session: p.entry.ID})
	if code != 0 {
		return code
	}
	if b.Type == 3 {
		e := &b.Roster[side][slot]
		e.Actor.CommandCount = 1
		e.Fields[0], e.Fields[4] = int32(slot), 1
	} else {
		var packet string
		now := max(b.Created, b.Now)
		if b.Type == 2 {
			packet = v.enterDuel(now)
		}
		if !s.enterSelectedPet(b, v, side, slot) {
			v.restoreDuel(now)
			b.Roster[side] = before
			return -1
		}
		v.login.State.OtherFlags &^= 0x100
		v.login.State.DataFlags1 &^= 1
		snapshotDurability(v.login.Items[:min(8, len(v.login.Items))])
		if packet != "" {
			s.sendSelection(p, []byte(packet))
		}
	}
	v.battle = h
	v.battleReturn = 0
	v.walk.battle = true
	p.recipient.Battle = int32(b.Number)
	return 0
}

func (s *server) battlePlayer(h battleHandle, e *game.BattleEntry) (*link, *player) {
	if e == nil || e.Actor.Player == nil {
		return nil, nil
	}
	l := e.Actor.Player
	p := s.links[e.Actor.Session.Slot]
	v := s.observer(p)
	if v == nil || p.entry.ID != e.Actor.Session || v.battle != h || &v.login != l || v.presence.Actor.Number() != e.Actor.Number {
		return nil, nil
	}
	return p, v
}

func (s *server) initializeBattle(h battleHandle) bool {
	b, ok := s.world.Battle(h)
	if !ok {
		return false
	}
	var notices game.BattleNotices
	notices.Reward = func(owner int, report game.BattleReward) {
		if p, v := s.battlePlayer(h, b.Entry(owner)); v != nil {
			s.deliverBattleReward(p, v, report, b.Now)
		}
	}
	notices.DuelUpdated = func(owner int, change, total int32) {
		if p, v := s.battlePlayer(h, b.Entry(owner)); v != nil {
			s.sendSelection(p, []byte(textPacket("hB", protocol.Number(change)+"|"+protocol.Number(total)+"|")))
		}
	}
	s.bindBattleSkills(h, b, &notices)
	s.bindBattlePets(h, b, &notices)
	if s.cfg.data.Crafting != nil {
		notices.Recalculate = func(a *game.BattleActor) bool {
			if a.Player != nil {
				return a.Player.Recalculate(s.cfg.data, s.cfg.primary) == nil
			}
			owner := b.Entry(a.Owner)
			if owner == nil || owner.Actor.Player == nil {
				return false
			}
			l := owner.Actor.Player
			for slot, pet := range l.Pets {
				if pet == a.Pet {
					return l.RecalculatePet(slot, s.cfg.data, s.cfg.primary) == nil
				}
			}
			return false
		}
	}
	floors, valid := s.duelPolicy()
	if !valid {
		return false
	}
	notices.WearFloors = floors
	notices.Wear = &s.wear
	fmt.Sscanf(s.cfg.primary.Text("trainjobrate", "1", 64), "%f", &notices.TrainingJobRate)
	notices.HeadMode = int(s.cfg.primary.Integer("useheadcoverlist", 0))
	notices.ResourceUpdated = func(owner int, mask, value int32) {
		if p, _ := s.battlePlayer(h, b.Entry(owner)); p != nil {
			s.sendSelection(p, []byte(maskedNumbers("aPc", mask, value)))
		}
	}
	notices.ReceiveLoot = func(owner, slot int, spawn *game.BattleSpawn, index int) bool {
		p, v := s.battlePlayer(h, b.Entry(owner))
		if v == nil || !s.world.TakeBattleItem(v.presence, &v.login, slot, spawn, index) {
			return false
		}
		view := inventoryView{s.cfg, &v.login, b.Now}
		if packet := view.slots(v.inventoryPage, slot); packet != "" {
			s.sendSelection(p, []byte(packet))
		}
		return true
	}
	notices.InventoryPage = func(owner int) int {
		_, v := s.battlePlayer(h, b.Entry(owner))
		if v == nil {
			return -1
		}
		return v.inventoryPage
	}
	notices.Hands = func(owner, selection int) (bool, bool, bool) {
		p, v := s.battlePlayer(h, b.Entry(owner))
		if v == nil {
			return false, false, false
		}
		return s.battleHands(p, v, selection, b.Now)
	}
	notices.EquipmentChange = func(owner, petSlot, slot int) bool {
		p, v := s.battlePlayer(h, b.Entry(owner))
		if v == nil {
			return false
		}
		return s.battleEquipmentChange(p, v, petSlot, slot, b.Now)
	}
	notices.Summon = func(position int, now time.Time) bool { return s.world.Summon(h, s.petFactory, position, now) }
	notices.Messages = resource.Messages(s.cfg.messages)
	notices.EscapeItem = func(number, slot int) bool {
		p, v := s.battlePlayer(h, b.Entry(number))
		if v == nil {
			return false
		}
		return s.useEscapeItem(p, v, slot, b.Now)
	}
	notices.EscapeSkill = func(grade, rate int32) string { return fmt.Sprintf(s.cfg.messages[353], grade, rate) }
	notices.Deliver = func(number int, transcript string) {
		if p, _ := s.battlePlayer(h, b.Entry(number)); p != nil {
			s.sendSelection(p, []byte(textPacket("LYIm", transcript)))
		}
	}
	if s.cfg.setup.Numbers["battledebugmsg"] != 0 {
		notices.ExperienceLocked = func(number int) {
			if p, _ := s.battlePlayer(h, b.Entry(number)); p != nil {
				s.sendSelection(p, []byte(textPacket("Zd", s.cfg.messages[699])))
			}
		}
		broadcast := func(message string) {
			packet := []byte(textPacket("Zd", message))
			for side := range b.Roster {
				for i := 0; i < 10; i++ {
					e := &b.Roster[side][i]
					if e.Actor.Player == nil || e.Actor.Player.State.DataFlags1&2 == 0 {
						continue
					}
					if p, _ := s.battlePlayer(h, e); p != nil {
						s.sendSelection(p, packet)
					}
				}
			}
		}
		notices.EscapeResult = func(name string, success bool, rate int32) {
			id := int32(635)
			if success {
				id = 634
			}
			broadcast(fmt.Sprintf(s.cfg.messages[id], name, rate))
		}
		notices.CaptureMessage = func(name, target string, created bool) {
			if created {
				broadcast(fmt.Sprintf(s.cfg.messages[0x79e], name, target))
			} else {
				broadcast(fmt.Sprintf(s.cfg.messages[0x2db], name))
			}
		}
		notices.HandsMessage = func(name string) { broadcast(fmt.Sprintf(s.cfg.messages[694], name)) }
		notices.ExperienceLost = func(name string, amount int32) { broadcast(fmt.Sprintf(s.cfg.messages[736], name, amount)) }
		notices.PositionChanged = func(int) { broadcast(s.cfg.messages[657]) }
		notices.Reverse = func(id int32, name string) { broadcast(fmt.Sprintf(s.cfg.messages[id], name)) }
		notices.StatusMessage = func(id int32, name string, slot int, duration int32) {
			broadcast(fmt.Sprintf(s.cfg.messages[id], name, slot, duration))
		}
		notices.Cure = func(caster, target string, success bool, flags uint32) {
			switch {
			case flags == 0x80000:
				broadcast(fmt.Sprintf(s.cfg.messages[718], caster, target))
			case success && flags != 0x10000000:
				broadcast(fmt.Sprintf(s.cfg.messages[717], target))
			default:
				broadcast(fmt.Sprintf(s.cfg.messages[719], target))
			}
		}
		notices.ForcedDeath = func(name string, rate int32, success bool) {
			id := int32(733)
			if success {
				id = 732
			}
			broadcast(fmt.Sprintf(s.cfg.messages[id], name, rate))
		}
		notices.Revived = func(name string) { broadcast(fmt.Sprintf(s.cfg.messages[720], name)) }
		notices.Guard = func(name string, pos int) { broadcast(fmt.Sprintf(s.cfg.messages[633], name, pos)) }
	}
	return b.Initialize(notices)
}

func (s *server) executeBattleTurn(h battleHandle, now time.Time) error {
	b, ok := s.world.Battle(h)
	if !ok {
		return fmt.Errorf("战斗槽位已释放")
	}
	err := b.ExecuteTurnAt(now, s.cfg.data, s.battleRules())
	if err == nil {
		for next := b.Watcher; next != (battleHandle{}); {
			w, live := s.world.Battle(next)
			if !live {
				return fmt.Errorf("观战槽位已释放")
			}
			for i := 0; i < 5; i++ {
				if p, _ := s.battlePlayer(next, &w.Roster[0][i]); p != nil {
					s.sendSelection(p, []byte(textPacket("LYIm", string(b.Transcript))))
				}
			}
			w.Phase = 10
			next = w.Watcher
		}
	}
	s.world.ClearEscapedEnemies(h)
	for side := range b.Roster {
		for slot := 0; slot < 5; slot++ {
			e := &b.Roster[side][slot]
			if e.Actor.State != 6 || e.Actor.Player == nil {
				continue
			}
			p, v := s.battlePlayer(h, e)
			if v == nil {
				continue
			}
			if message := s.leaveParty(p, v); message != "" {
				s.sendSelection(p, []byte(message))
			}
			dest := e.Actor.FlyTo
			if !s.detachCombatant(p.entry.ID, v) {
				return fmt.Errorf("战斗逃跑清理失败")
			}
			if dest != nil && !s.transferPlayers(p, point(game.Cell{Map: dest[0], Floor: dest[1], X: dest[2], Y: dest[3]}), now, false, nil) {
				return fmt.Errorf("放逐回城失败")
			}
		}
	}
	return err
}

func (s *server) releaseBattle(h battleHandle) bool {
	b, ok := s.world.Battle(h)
	if !ok || b.Executing() {
		return false
	}
	for side := range b.Roster {
		for i := 4; i >= 0; i-- {
			e := &b.Roster[side][i]
			if e.Actor.Player == nil {
				continue
			}
			v := s.saves.players[e.Actor.Session]
			if v != nil && v.battle == h && e.Actor.Player == &v.login && !s.exitCombatant(h, b, e, v, false, false) {
				return false
			}
		}
	}
	for b.Type != 3 && b.Watcher != (battleHandle{}) {
		w, live := s.world.Battle(b.Watcher)
		if !live || w.Type != 3 || w.Observed != h || w.PreviousWatcher != h || !s.releaseBattle(b.Watcher) {
			return false
		}
	}
	return s.world.ReleaseBattle(h)
}
