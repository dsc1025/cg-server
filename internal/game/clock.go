package game

import "time"

func (t Tick) GameSeconds() uint32    { return uint32(t.Game.Unix()) }
func Elapsed(now, then uint32) uint32 { return now - then }

type Schedule struct{ Months, Days, Hours, Minutes []int }

func matches(values []int, limit, n int) bool {
	if len(values) > 0 && values[0] == 9999 {
		return true
	}
	for _, v := range values[:min(len(values), limit)] {
		if v == -1 {
			break
		}
		if v == n {
			return true
		}
	}
	return false
}
func (s Schedule) Matches(local time.Time) bool {
	// The legacy minute scan uses 24 of the 60 slots.
	return matches(s.Months, 12, int(local.Month())) && matches(s.Days, 31, local.Day()) && matches(s.Hours, 24, local.Hour()) && matches(s.Minutes, 24, local.Minute())
}
