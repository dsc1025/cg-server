package character

func (s *State) EntryFlags() int32 {
	s.DataFlags1 &^= 0xd2
	f := s.DataFlags1
	return int32(f>>3&1 | f>>2&8 | f>>4&64)
}
func (s *State) SetClientFlags(flags uint32) {
	mapped := flags&1<<3 | flags&0x3c<<2 | flags&0x40<<4
	s.DataFlags1 = s.DataFlags1&^0x4f8 | mapped
}
