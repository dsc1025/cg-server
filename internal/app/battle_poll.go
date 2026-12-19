package app

import (
	"fmt"
	"time"

	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/resource"
)

func (s *server) tickBattles(t game.Tick) error {
	if t.Draining {
		return nil
	}
	return s.world.EachBattle(func(h battleHandle, b *game.BattleRuntime) error {
		if b.AbortPending {
			s.reclaimBattle(h, b)
			return nil
		}
		if err := s.pollBattle(h, b, t.GameTime()); err != nil {
			s.cfg.events.print("[战斗] %d 回合 %d 中止 %v", h.Number(), b.Round, err)
			if _, live := s.world.Battle(h); live {
				b.AbortPending = true
				s.releaseBattle(h)
			}
		}
		return nil
	})
}

func (s *server) battleWatchers(b *game.BattleRuntime, scene string) bool {
	ready := true
	for h := b.Watcher; h != (battleHandle{}); {
		w, ok := s.world.Battle(h)
		if !ok {
			return false
		}
		if scene != "" || w.Phase == 6 {
			current := scene
			if current == "" {
				current = b.Scene(s.cfg.data, int(s.cfg.primary.Integer("useheadcoverlist", 0)), true)
			}
			flags := 0x1c
			for i := 0; i < 5; i++ {
				e := &w.Roster[0][i]
				if p, _ := s.battlePlayer(h, e); p != nil {
					if e.Actor.State == 8 {
						flags = 0x5c
					}
					s.sendSelection(p, []byte(textPacket("LYIm", fmt.Sprintf("P|14|%X|0", flags))+textPacket("LYIm", current)))
				}
			}
			w.Phase = 7
		}
		if w.Phase != 9 {
			ready = false
		}
		h = w.Watcher
	}
	return ready
}

func (s *server) requestBattleCommands(h battleHandle, b *game.BattleRuntime, now int32) {
	scene := b.Scene(s.cfg.data, int(s.cfg.primary.Integer("useheadcoverlist", 0)), false)
	var petMask uint32
	for side := range b.Roster {
		for i := 0; i < 5; i++ {
			e := &b.Roster[side][i]
			p, v := s.battlePlayer(h, e)
			if v == nil {
				continue
			}
			details := ""
			if slot := int(v.login.State.DefaultPet); uint(slot) < 5 && v.login.Pets[slot] != nil {
				details = petDetails(&v.login, slot)
			}
			request := b.CommandRequest(e, s.cfg.data, v.limits.Bag, &petMask)
			s.sendSelection(p, []byte(details+textPacket("LYIm", request)+textPacket("LYIm", scene)))
			if b.Phase == 1 && v.login.State.Debugger != 0 {
				s.cfg.events.print("[战斗] 首轮 battle=%d actor=%d menu=%s pet=%d sideFlags=%X sceneBytes=%d closing=%t", b.Number, e.Actor.Number, request, v.login.State.DefaultPet, b.SideFlags, len(scene), p.entry.Closing)
			}
		}
	}
	s.battleWatchers(b, scene)
	b.BeginCommands(now)
	s.battleReady(h)
}

func (s *server) encounterTalk(h battleHandle, b *game.BattleRuntime) bool {
	b.LevelAverages(s.cfg.primary.Integer("avglvmode", 0) == 1)
	return b.EncounterTalk(s.cfg.data, resource.Messages(s.cfg.messages), func(name, text string, color, mode int32) {
		p, v := s.battlePlayer(h, b.Entry(b.Initiator))
		if v == nil {
			return
		}
		prefix := "P|"
		if color >= 1000 && color <= 1009 {
			prefix += "[MIC]"
			color -= 1000
		}
		packet := []byte(chatPacket(-1, prefix+prepared(name+": "+text, 255-len(prefix)), color, mode))
		for _, peer := range s.partyPeers(p, v) {
			if peer != nil {
				s.sendSelection(peer, packet)
			}
		}
	})
}

func (s *server) pollBattle(h battleHandle, b *game.BattleRuntime, now time.Time) error {
	if b.Type != 3 {
		prev := h
		for next := b.Watcher; next != (battleHandle{}); {
			w, ok := s.world.Battle(next)
			if !ok || w.Type != 3 || w.Observed != h || w.PreviousWatcher != prev {
				return fmt.Errorf("观战链异常")
			}
			prev, next = next, w.Watcher
		}
	}
	for side := range b.Roster {
		for i := 4; i >= 0; i-- {
			e := &b.Roster[side][i]
			if !e.Exiting {
				continue
			}
			id := e.Actor.Session
			v := s.saves.players[id]
			if v == nil || v.battle != h || e.Actor.Player != &v.login || !s.detachCombatant(id, v) {
				return fmt.Errorf("退场续处理失败")
			}
			if _, live := s.world.Battle(h); !live {
				return nil
			}
		}
	}
	n := int32(now.Unix())
	if b.Phase == 3 {
		b.Now = n
		if !s.world.SettleBattleRewards(h, s.cfg.data, s.cfg.primary) {
			return fmt.Errorf("奖励结算失败")
		}
		if !s.releaseBattle(h) {
			return fmt.Errorf("结算离场失败")
		}
		return nil
	}
	if b.Phase == 1 {
		b.Round, b.Now = 0, n
		if !s.encounterTalk(h, b) || !s.initializeBattle(h) {
			return fmt.Errorf("初始化失败")
		}
		s.requestBattleCommands(h, b, n)
		return nil
	}
	ready := true
	if b.CommandsDue(n) {
		ready = s.battleWatchers(b, "")
	}
	poll := b.PollCommands(n, ready)
	if poll.Timeout && s.cfg.setup.Numbers["battledebugmsg"] != 0 {
		for side := range b.Roster {
			for i := 0; i < 5; i++ {
				if p, v := s.battlePlayer(h, &b.Roster[side][i]); v != nil && v.login.State.DataFlags1&2 != 0 {
					s.sendSelection(p, []byte(textPacket("Zd", s.cfg.messages[645])))
				}
			}
		}
	}
	for i, num := range append(poll.Leave, poll.TimedOut...) {
		p, v := s.battlePlayer(h, b.Entry(num))
		if v == nil {
			continue
		}
		b.Now = n
		if !s.detachCombatant(p.entry.ID, v) {
			return fmt.Errorf("离场失败 %d", num)
		}
		if i >= len(poll.Leave) {
			s.sendSelection(p, []byte(s.leaveParty(p, v)+textPacket("Zd", s.cfg.messages[646])+textPacket("LYIm", "BU")))
		}
		if _, live := s.world.Battle(h); !live {
			return nil
		}
	}
	if !poll.Execute {
		return nil
	}
	b.Now = n
	if b.Type != 2 && !b.EnemyCommands(0, s.cfg.data) {
		return fmt.Errorf("怪物指令失败")
	}
	if err := s.executeBattleTurn(h, now); err != nil {
		return err
	}
	if _, live := s.world.Battle(h); !live {
		return nil
	}
	if b.AdvanceRound() {
		switch s.nextBattleWave(h, now) {
		case 1:
			if !s.encounterTalk(h, b) {
				return fmt.Errorf("下一波台词失败")
			}
			b.Winner = -1
		case 0:
			b.Phase = 3
		default:
			return fmt.Errorf("下一波生成失败")
		}
	}
	s.requestBattleCommands(h, b, n)
	return nil
}
