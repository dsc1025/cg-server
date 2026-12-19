package resource

type DungeonRoom struct{ X, Y, Width, Height int }

func (p FloorPlan) PlaceRooms(tiles []uint16, r Random) ([]DungeonRoom, bool) {
	if r == nil || p.Width < 1 || p.Height < 1 || p.Width > 65535 || p.Height > 65535 || int64(p.Width)*int64(p.Height) != int64(len(tiles)) {
		return nil, false
	}
	for _, n := range p.Room {
		if n < 1 || n > 65535 {
			return nil, false
		}
	}
	clear(tiles)
	rooms := make([]DungeonRoom, 0, 20)
	for range 20 {
		for range 10 {
			width, height := r(int(p.Room[0]), int(p.Room[1])), r(int(p.Room[2]), int(p.Room[3]))
			if width < 1 || width > 65535 || height < 1 || height > 65535 {
				return nil, false
			}
			x, y := max(3, r(3, p.Width-width-3)), max(3, r(3, p.Height-height-3))
			if x > p.Width-width-3 || y > p.Height-height-3 {
				break
			}
			overlap := false
			for yy := y - 3; yy < y+height+3 && !overlap; yy++ {
				for _, tile := range tiles[yy*p.Width+x-3 : yy*p.Width+x+width+3] {
					if tile != 0 {
						overlap = true
						break
					}
				}
			}
			if overlap {
				continue
			}
			rooms = append(rooms, DungeonRoom{x, y, width, height})
			for yy := y; yy < y+height; yy++ {
				for xx := x; xx < x+width; xx++ {
					tiles[yy*p.Width+xx] = p.Tiles[0]
				}
			}
			break
		}
	}
	return rooms, true
}

func (p FloorPlan) StairRooms(rooms []DungeonRoom, shuffle func([]int, int) bool) ([]int, bool) {
	minimum := 10
	if p.Tiles[7] != 0 {
		minimum = 7
	}
	var indices []int
	for i, room := range rooms {
		if room.Width >= minimum && room.Height >= minimum {
			indices = append(indices, i)
		}
	}
	if len(indices) == 0 || shuffle == nil || !shuffle(indices, 2*len(rooms)) {
		return nil, false
	}
	return indices, true
}
