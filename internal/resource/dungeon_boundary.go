package resource

type DungeonBoundary struct {
	Room      DungeonRoom
	Direction int
	Wall      uint16
	Special   bool
}

func (p FloorPlan) Boundaries(room DungeonRoom, linked [4]bool, kind int, shuffle func([]int, int) bool, apply func(DungeonBoundary) (int, bool)) bool {
	if apply == nil || p.Border < 1 {
		return false
	}
	var choices []int
	if p.Variation != 0 && kind == 0 && room.Width >= int(p.Border) && room.Height >= int(p.Border) {
		for i, used := range linked {
			if !used {
				choices = append(choices, i+1)
			}
		}
	}
	start := 1
	if len(choices) > 0 {
		if shuffle == nil || !shuffle(choices, len(choices)*2) {
			return false
		}
		start = choices[0]
	}
	walls := [4]uint16{p.Tiles[3], p.Tiles[5], p.Tiles[4], p.Tiles[6]}
	continuation := 0
	for step := range 4 {
		direction := (start-1+step)%4 + 1
		segment := room
		if len(choices) > 0 && step == 1 {
			switch start {
			case 1:
				segment.Height += segment.Y - continuation
				segment.Y = continuation
			case 2:
				segment.Width = continuation - segment.X + 1
			case 3:
				segment.Height = continuation - segment.Y + 1
			case 4:
				segment.Width += segment.X - continuation
				segment.X = continuation
			}
		}
		var ok bool
		continuation, ok = apply(DungeonBoundary{segment, direction, walls[direction-1], len(choices) > 0 && step == 0})
		if !ok {
			return false
		}
	}
	return true
}
