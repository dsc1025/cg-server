package game

import (
	"github.com/dsc1025/cg-server/internal/resource"
	"math"
	"time"
)

type BattleNotices struct {
	Reward           func(owner int, report BattleReward)
	RewardParty      func(owner int) (members int, leader bool)
	ForcedDeath      func(name string, rate int32, success bool)
	Mounted          func(owner int, grade, steps int32) bool
	Dismount         func(owner int) bool
	DuelUpdated      func(owner int, change, total int32)
	ReceiveLoot      func(owner, slot int, spawn *BattleSpawn, index int) bool
	ResourceUpdated  func(owner int, mask, value int32)
	ExperienceLost   func(name string, amount int32)
	Hands            func(owner, selection int) (emit, changed, ok bool)
	HandsMessage     func(name string)
	Recalculate      func(*BattleActor) bool
	PetLeave         func(owner, slot, number int) bool
	PetEnter         func(owner, side, slot int) bool
	CapturePet       func(owner int, enemy *BattleActor) int
	CaptureMessage   func(name, target string, created bool)
	CaptureLeave     func(*BattleSpawn)
	CaptureRefresh   func(owner, slot int) bool
	PetChanged       func(owner, slot int, mask int32)
	SkillRate        *int32
	SkillFever       func(number int, now int32) bool
	SkillMessage     func(number int, id int32, total, experience int32)
	SkillUpdated     func(number, slot int, level, riding bool) bool
	RidingTurn       func(number int) bool
	ConsumeFever     func(number int, now, amount int32) bool
	RidingExpired    func(number int) bool
	Reverse          func(id int32, name string)
	StatusMessage    func(id int32, name string, slot int, duration int32)
	Cure             func(caster, target string, success bool, flags uint32)
	Revived          func(name string)
	TrainingJobRate  float32
	InventoryPage    func(owner int) int
	EquipmentChange  func(owner, petSlot, slot int) bool
	HeadMode         int
	WearFloors       resource.DuelPolicy
	Wear             *WearRules
	Summon           func(position int, now time.Time) bool
	Messages         resource.Messages
	EscapeItem       func(number, slot int) bool
	EscapeSkill      func(grade, rate int32) string
	EscapeResult     func(name string, success bool, rate int32)
	Guard            func(name string, position int)
	Deliver          func(number int, transcript string)
	ExperienceLocked func(number int)
	PositionChanged  func(number int)
}

func (b *BattleRuntime) Initialize(notices BattleNotices) bool {
	if b.roll == nil || b.Phase != 1 || b.initialized {
		return false
	}
	var views [2][10]BattleView
	var total, count int32
	for side := range views {
		for slot := range views[side] {
			e := &b.Roster[side][slot]
			if e.Actor.Number < 0 {
				continue
			}
			v, _ := e.Actor.view(nil)
			views[side][slot] = v
			if b.Type != 2 && side == 1 {
				total += v.Level
				if slot != 1 || count != 0 {
					count++
				}
			}
		}
	}
	result := 0
	if owner := b.Entry(b.Initiator); owner != nil && b.Type != 2 && b.SkillFlags&4 == 0 {
		var ok bool
		result, ok = b.Surprise(owner.Actor.Player, views, false)
		if !ok {
			return false
		}
	}
	b.Output, b.Deferred, b.Transcript = b.Output[:0], b.Deferred[:0], b.Transcript[:0]
	b.initialized = true
	b.notices = notices
	if count == 0 {
		b.EnemyLevelTotal, b.Counters[1] = 1, 1
	} else {
		b.EnemyLevelTotal = total
		average := float32(total) / float32(count)
		if average < 0 {
			average = 1
		}
		b.Counters[1] = math.MinInt32
		if average < 2147483648 {
			b.Counters[1] = int32(average)
		}
		for i := 0; i < 10; i++ {
			e := &b.Roster[0][i]
			l := e.Actor.Player
			if l == nil || float32(max(1, l.Status.LevelLimit/2-3)) <= average {
				continue
			}
			e.Fields[3] |= 4
			if l.State.DataFlags1&2 != 0 && notices.ExperienceLocked != nil {
				notices.ExperienceLocked(e.Actor.Number)
			}
		}
	}
	if result == 0 {
		return true
	}
	side := 2 - result
	b.SideFlags[side] |= 1
	b.Surprised = true
	for i := 0; i < 5; i++ {
		if views[side][i].Kind != int32(side+1) {
			continue
		}
		e := &b.Roster[side][i]
		from := 10*side + int(e.Fields[0])
		if !b.swapRows(from, true) {
			return false
		}
	}
	return true
}
