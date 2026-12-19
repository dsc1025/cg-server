package game

import (
	"github.com/dsc1025/cg-server/internal/resource"
	"strings"
	"unicode/utf8"
)

const battleBufferSize = 0x40000

type BattleOutput []byte

func (o *BattleOutput) Append(text string) bool {
	if len(text) >= battleBufferSize-len(*o)-1 || strings.IndexByte(text, 0) >= 0 {
		return false
	}
	*o = append(*o, text...)
	return true
}

func (o *BattleOutput) Reward(text string) {
	space := battleBufferSize - len(*o) - 1
	if space <= 0 {
		return
	}
	if len(text) > space {
		for space > 0 && !utf8.RuneStart(text[space]) {
			space--
		}
		text = text[:space]
	}
	*o = append(*o, text...)
}

type BattleRuntime struct {
	Completion                         func()
	AbortPending                       bool
	loot                               *battleLoot
	rewards                            *battleRewards
	instantRate                        int32
	queued                             []queuedBattleAction
	skillUpdates                       []int
	passiveGains                       [2][10]uint32
	modifierPositions                  []int
	revivedPositions                   [41]int
	barriers                           [2]battleBarrier
	coverPosition                      int
	selection                          func() uint32
	guardians                          *battleGuardians
	commandTime, lastPoll              int32
	Category                           int
	Presentation                       uint32
	EnemyLevel, EnemyLevelRange        int32
	AccountingMode, NextWave           int
	nextWaveMap                        *resource.Map
	ExperienceTotal                    int32
	fame                               fameBounds
	Opponent                           int
	Resource                           uint32
	Observed, PreviousWatcher, Watcher Handle[BattleRuntime]
	WeaponClass, Animation             int32
	Created, Microseconds              int32
	Phase, Type, Initiator, Winner     int
	Round, EnemyLevelTotal             int32
	Counters, Markers                  [2]int32
	SkillFlags, MagicFlags             uint32
	MagicDuration                      int32
	FieldRate                          int32
	SideKind                           [2]int
	SideFlags                          [2]uint32
	Roster                             [2][11]BattleEntry
	HitCounts                          [20]int32
	Order                              []BattleAction
	Players                            []int
	Mode                               int
	PositionCounts                     [20]int32
	Surprised                          bool
	initialized                        bool
	notices                            BattleNotices
	executing, executed                bool
	executedRound                      int32
	Number                             int
	Now                                int32
	Output, Deferred, Transcript       BattleOutput
	workspace                          [120]int32
	roll                               resource.Random
}

func (w *World) AcquireBattle(now int32, roll resource.Random) (Handle[BattleRuntime], bool) {
	if roll == nil {
		return Handle[BattleRuntime]{}, false
	}
	pool := w.battles
	if len(pool.entries) == pool.limit && len(pool.free) > 1 {
		best := 0
		for i, n := range pool.free {
			if uint(n-w.battleCursor) < uint(pool.free[best]-w.battleCursor) {
				best = i
			}
		}
		pool.free[0], pool.free[best] = pool.free[best], pool.free[0]
	}
	h, ok := pool.Acquire(BattleRuntime{Now: now, roll: roll, fame: readFameBounds(nil)})
	if ok {
		w.battleCursor = h.Number() + 1
		b, _ := w.battles.Lookup(h)
		b.Number = h.Number()
		b.Created = now
		b.Phase, b.Round, b.Winner, b.Initiator = 1, 1, -1, -1
		b.NextWave = -1
		for side := range b.Roster {
			for slot := range b.Roster[side] {
				b.Roster[side][slot].reset()
			}
		}
		b.ResetWorkspace()
	}
	return h, ok
}
func (w *World) Battle(h Handle[BattleRuntime]) (*BattleRuntime, bool) { return w.battles.Lookup(h) }
func (w *World) LinkWatcher(h, observed Handle[BattleRuntime]) bool {
	b, ok := w.Battle(h)
	target, live := w.Battle(observed)
	if !ok || !live || target.AbortPending || h == observed || b.Type != 3 || b.Initiator < 0 || target.Type == 3 || b.Observed != (Handle[BattleRuntime]{}) {
		return false
	}
	next := target.Watcher
	if next != (Handle[BattleRuntime]{}) {
		following, ok := w.Battle(next)
		if !ok || following.PreviousWatcher != observed {
			return false
		}
		following.PreviousWatcher = h
	}
	b.Phase, b.Round, b.Resource = 6, target.Round, target.Resource
	b.SideKind = [2]int{}
	b.Observed, b.PreviousWatcher, b.Watcher = observed, observed, next
	target.Watcher = h
	return true
}

func (w *World) ReleaseBattle(h Handle[BattleRuntime]) bool {
	b, ok := w.Battle(h)
	if !ok || b.executing {
		return false
	}
	if prev, ok := w.Battle(b.PreviousWatcher); ok && prev.Watcher == h {
		prev.Watcher = b.Watcher
	}
	if next, ok := w.Battle(b.Watcher); ok && next.PreviousWatcher == h {
		next.PreviousWatcher = b.PreviousWatcher
	}
	for side := range b.Roster {
		for i := range b.Roster[side] {
			b.Roster[side][i].Actor.EndRidingBattle()
			w.releaseSpawn(b.Roster[side][i].Actor.Spawn)
		}
	}
	b.releaseLoot()
	*b = BattleRuntime{}
	return w.battles.Release(h)
}

func (b *BattleRuntime) ResetWorkspace() {
	for i := range b.workspace {
		if i < 40 {
			b.workspace[i] = 1
		} else {
			b.workspace[i] = -1
		}
	}
}

// Counts 40 and 41 share storage with targets 0 and 1. Target -1 is count 39.
func (b *BattleRuntime) AttackCount(index int) *int32 {
	if index < 0 || index >= 42 {
		return nil
	}
	return &b.workspace[index]
}
func (b *BattleRuntime) Target(index int) *int32 {
	if index < -1 || index >= 80 {
		return nil
	}
	return &b.workspace[40+index]
}
