#include <Windows.h>
#include <iostream>
#include <array>
#include <chrono>
#include <string>
#include <vector>
#include <random>
#include <cstdlib>
#include "levels.cpp"

enum Direction {
  LEFT,
  UP,
  RIGHT,
  DOWN
};

struct Animation {

  const static int frame_count = 3;
  wchar_t frames[frame_count] = {L'\x25cb', L'\x25cc', L'\x263c'};
  int frame_current;
  COORD pos;

  Animation( COORD pos ) : pos(pos) { frame_current = 0; }

};

struct COORDF {
  float x;
  float y;
  COORDF( float x, float y ) : x(x), y(y) {}
  COORDF& operator= (const COORD &coord) {
    x = coord.X;
    y = coord.Y;
    return *this;
  }
  // The const after the function name means that the member variables will not be modified
  COORD to_coord() const {
    return {static_cast<SHORT>(x), static_cast<SHORT>(y)};
  }
};

struct Player {
  COORD pos;
  wchar_t symbol;
  //Player( COORD pos, wchar_t symbol ) : ()
};

struct Arena {
  int width;
  int height;
  COORD origin;
};

struct Monster {
  
  enum Color {
    NEUTRAL    = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE,
    AGGRESSIVE = FOREGROUND_RED,
    STRONG     = FOREGROUND_BLUE | FOREGROUND_INTENSITY,
    STRONGER   = FOREGROUND_GREEN | FOREGROUND_INTENSITY,
    STRONGEST  = FOREGROUND_RED | FOREGROUND_BLUE | FOREGROUND_INTENSITY
  };

  COORDF pos;
  COORD dir;
  int life_time;
  int vision;
  float speed;
  wchar_t symbol;
  COORD destination;
  Color color;

  Monster( COORDF pos, COORD dir, int vision, float speed, wchar_t symbol )
        : pos(pos), dir(dir), vision(vision), speed(speed), symbol(symbol) {
    destination = pos.to_coord();
    color = Color::NEUTRAL;
    life_time = 0;
  }

  int score_multiplier() {
    
    int score = 1;
    if ( color == AGGRESSIVE )
      score = 2;

    if( life_time >= 100 && life_time <= 300 )
      score *= 2;
    else if( life_time > 300 && life_time < 900 )
      score *= 3;
    else if( life_time > 900 )
      score *= 4;

    return score;
  }

  void set_color() {
    if( life_time >= 100 && life_time <= 300 )
      color = STRONG;
    else if( life_time > 300 && life_time < 900 )
      color = STRONGER;
    else if( life_time > 900 )
      color = STRONGEST;
    else
      color = NEUTRAL;
  }
};

struct Projectile {
  COORDF pos;
  COORD dir;
  float speed;
  wchar_t symbol;
  Projectile( COORDF pos, COORD dir, float speed, wchar_t symbol ) : pos(pos), dir(dir), speed(speed), symbol(symbol) {}
};

constexpr wchar_t wall_light = L'\x2591';
constexpr wchar_t wall_medium = L'\x2592';
constexpr wchar_t wall_heavy = L'\x2593';
constexpr wchar_t wall_solid = L'\x2588';

constexpr int projectile_max = 6;

Player player;
Arena arena;
COORD screen;
COORD screen_output;
Level current_level;
int score;
std::vector<Projectile> Projectiles;
std::vector<Monster> Monsters;
std::vector<Animation> Animations;
float monster_spawn_timer;

COORDF coord_to_coordf( COORD c ) {
  return {static_cast<float>(c.X), static_cast<float>(c.Y)};
 }

COORD coord_offset( COORD origin, SHORT x_offset, SHORT y_offset ) {
  return {static_cast<SHORT>(origin.X + x_offset), static_cast<SHORT>(origin.Y + y_offset)};
}

void screen_write( HANDLE output, std::string msg ) {
  DWORD chars_written;
  SetConsoleCursorPosition( output, screen_output );
  WriteConsole( output, msg.c_str(), msg.size(), &chars_written, NULL );
  ++screen_output.Y;
}

bool projectile_move( HANDLE output, Projectile &p ) {

  COORDF npos = {p.pos.x + (p.dir.X * p.speed), p.pos.y + (p.dir.Y * p.speed)};

  // OUT OF BOUNDS
  if( npos.x <= 0 ) return false;
  if( npos.x >= screen.X ) return false;
  if( npos.y <= 0 ) return false;
  if( npos.y >= screen.Y ) return false;

  // CHECK IF IN NEXT CELL
  if( (p.dir.X != 0 && abs(static_cast<int>(npos.x) - static_cast<int>(p.pos.x)) < 1) ||
      (p.dir.Y != 0 && abs(static_cast<int>(npos.y) - static_cast<int>(p.pos.y)) < 1) ) {
    p.pos = npos;
    return true;
  }

  wchar_t cell[1];
  DWORD chars_read;
  ReadConsoleOutputCharacterW( output, cell, 1, {static_cast<SHORT>(npos.x), static_cast<SHORT>(npos.y)}, &chars_read );

  if( cell[0] != wall_solid ) {
    p.pos = npos;
    return true;
  }

  return false;

}

void projectile_draw( HANDLE output, const Projectile &p ) {
  DWORD chars_written;
  FillConsoleOutputCharacterW( output, p.symbol, 1, p.pos.to_coord(), &chars_written );
}

void animation_draw( HANDLE output, const Animation &a ) {
  DWORD chars_written;
  FillConsoleOutputCharacterW( output, a.frames[a.frame_current], 1, a.pos, &chars_written );
  FillConsoleOutputAttribute( output, BACKGROUND_RED, 1, a.pos, &chars_written );
}

bool player_move( HANDLE output, COORD npos ) {

  if( npos.X < 0 ) return false;
  if( npos.X >= screen.X ) return false;
  if( npos.Y < 0 ) return false;
  if( npos.Y >= screen.Y ) return false;

  wchar_t cells[1];
  DWORD chars_read;
  ReadConsoleOutputCharacterW( output, cells, 1, npos, &chars_read );

  if( cells[0] == wall_solid ) return false;

  return true;
}

void player_draw( HANDLE output, COORD pos ) {
  DWORD chars_written;
  FillConsoleOutputCharacterW( output, player.symbol, 1, pos, &chars_written );
}

void arena_draw( HANDLE output ) {
  
  DWORD chars_written;
  
  // TOP
  FillConsoleOutputCharacterW( output, wall_solid, arena.width+2, coord_offset(arena.origin, -1, -1), &chars_written );

  // SIDES
  for( int i = 0; i < arena.height; ++i ) {
    FillConsoleOutputCharacterW( output, wall_solid, 1, coord_offset(arena.origin, -1, i), &chars_written );
    FillConsoleOutputCharacterW( output, wall_solid, 1, coord_offset(arena.origin, arena.width, i), &chars_written );
  }

  // BOTTOM
  FillConsoleOutputCharacterW( output, wall_solid, arena.width+2, coord_offset(arena.origin, -1, arena.height), &chars_written );

  // DRAW LEVEL
  std::vector<std::wstring> lvl = current_level.get_current();
  for( int i = 0; i < lvl.size(); ++i ) {
    const wchar_t *lplvl = lvl[i].c_str();
    WriteConsoleOutputCharacterW( output, lplvl, arena.width, coord_offset(arena.origin, 0, i), &chars_written );
  }

  // DEBUG CORNER CHECK
  //FillConsoleOutputCharacterW( output, L'$', 1, arena.origin, &chars_written );
  //FillConsoleOutputCharacterW( output, L'$', 1, coord_offset(arena.origin, arena.width-1, 0), &chars_written );
  //FillConsoleOutputCharacterW( output, L'$', 1, coord_offset(arena.origin, arena.width-1, arena.height-1), &chars_written );
  //FillConsoleOutputCharacterW( output, L'$', 1, coord_offset(arena.origin, 0, arena.height-1), &chars_written );
}

void projectile_spawn( HANDLE output, COORD pos, COORD dir, float speed ) {

  wchar_t symbol;

  if( dir.X == -1 ) symbol = L'\x2190';
  else if( dir.Y == -1 ) symbol = L'\x2191';
  else if( dir.X == 1 ) symbol = L'\x2192';
  else if( dir.Y == 1 ) symbol = L'\x2193';

  DWORD chars_read;
  wchar_t cells[1];
  ReadConsoleOutputCharacterW( output, cells, 1, pos, &chars_read );

  if( cells[0] != ' ' ) return;

  Projectiles.push_back( Projectile({static_cast<float>(pos.X), static_cast<float>(pos.Y)}, dir, speed, symbol) );
}

void monster_spawn() {

  srand(time(0));

  int side = rand() % 4;
  SHORT row = rand() % arena.height;
  SHORT col = rand() % arena.width;

  // side L T R B
  COORD spawn{};
  switch( side ) {
    case 0:
      spawn = coord_offset( arena.origin, 0, row );
      break;
    case 1:
      spawn = coord_offset( arena.origin, col, 0 );
      break;
    case 2:
      spawn = coord_offset( arena.origin, arena.width-1, row );
      break;
    case 3:
      spawn = coord_offset( arena.origin, col, arena.height-1 );
      break;
  } 

  COORD dir = {rand() % 3 - 1, rand() % 3 - 1};
  char symbol = rand() % 26 + (int)'A';
  Monsters.push_back( Monster( coord_to_coordf(spawn), dir, 4, 0.04f, symbol) );
}

void monster_draw( HANDLE output, const Monster &mon ) {
  DWORD chars_written;
  WriteConsoleOutputCharacterW( output, &mon.symbol, 1, mon.pos.to_coord(), &chars_written );
  
  WORD attr = static_cast<WORD>(mon.color);
  WriteConsoleOutputAttribute( output, &attr, 1, mon.pos.to_coord(), &chars_written );
}

void monster_move( HANDLE output, Monster &mon ) {

  COORD ncell = mon.pos.to_coord();

  // CHOOSE NEW DESTINATION IN ARENA
  if( ncell.X == mon.destination.X && ncell.Y == mon.destination.Y ) {
    srand(time(0));
    mon.destination = { 
      static_cast<SHORT>(rand() % arena.width + arena.origin.X), 
      static_cast<SHORT>(rand() % arena.height + arena.origin.Y)
    };
    return;
  }

  // CORRECT DIRECTION
  if( mon.destination.X < ncell.X ) mon.dir.X = -1;
  else if( mon.destination.X > ncell.X ) mon.dir.X = 1;
  else mon.dir.X = 0;

  if( mon.destination.Y < ncell.Y ) mon.dir.Y = -1;
  else if( mon.destination.Y > ncell.Y ) mon.dir.Y = 1;
  else mon.dir.Y = 0;

  // screen_write( output, "ncell " + std::to_string(ncell.X) + ", " + std::to_string(ncell.Y) +
  //                       " dest  " + std::to_string(mon.destination.X) + ", " + std::to_string(mon.destination.Y));

  COORDF npos = { mon.pos.x + (mon.dir.X * mon.speed), mon.pos.y + (mon.dir.Y * mon.speed) };
  ncell = npos.to_coord();

  // UPDATE POSITION & RETURN IF IN SAME CELL
  if( (std::abs(ncell.X - static_cast<int>(mon.pos.x)) < 1 && mon.dir.X != 0) ||
      (std::abs(ncell.Y - static_cast<int>(mon.pos.y)) < 1 && mon.dir.Y != 0) ) {
    //mon.pos = npos;
    //return;
  }

  // CHECK BOUNDS
  if( ncell.X < arena.origin.X ) return;
  if( ncell.X >= arena.origin.X + arena.width ) return;
  if( ncell.Y < arena.origin.Y ) return;
  if( ncell.Y >= arena.origin.Y + arena.height ) return;

  // CHECK CELL
  DWORD chars_read;
  wchar_t cells[1];
  ReadConsoleOutputCharacterW( output, cells, 1, ncell, &chars_read );

  // CHOOSE NEW DESTINATION
  if( cells[0] == wall_solid ) {
    srand(time(0));
    mon.destination = { 
      static_cast<SHORT>(rand() % arena.width + arena.origin.X), 
      static_cast<SHORT>(rand() % arena.height + arena.origin.Y)
    };
    return;
  }

  // FREE TO MOVE
  mon.pos = npos;
}

void monster_seek_player( HANDLE output, Monster &mon ) {

  int vision_w = mon.vision*2 + 1;
  int vision_h = mon.vision*2 + 1;
  CHAR_INFO *vision_cells = new CHAR_INFO[vision_w*vision_h];

  // for( int y = 0; y < vision_h; ++y ) {
  //   for( int x = 0; x < vision_w; ++x ) {
  //     vision_cells[y * vision_w + x].Attributes = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE;
  //     vision_cells[y * vision_w + x].Char.AsciiChar = '.';
  //   }
  // }

  COORD vision_size = {static_cast<SHORT>(vision_w), static_cast<SHORT>(vision_h)};
  SMALL_RECT region;
  region.Left   = mon.pos.x - mon.vision;
  region.Top    = mon.pos.y - mon.vision;
  region.Right  = region.Left + (vision_w -1);
  region.Bottom = region.Top  + (vision_h -1);

  //WriteConsoleOutput( output, vision_cells, vision_size, {0, 0}, &region );
  /****************************************** */

  ReadConsoleOutputW( output, vision_cells, vision_size, {0, 0}, &region );

  bool found = false;
  for( int y = 0; y < vision_h; ++y ) {
    for( int x = 0; x < vision_w; ++x ) {
      if( vision_cells[y * vision_w + x].Char.UnicodeChar != player.symbol ) continue;
      found = true;
      break;
    }
    if( found ) break;
  }
  
  if( found ) {
    mon.destination = {player.pos.X, player.pos.Y};
    mon.color = Monster::AGGRESSIVE;
  } else {
    mon.set_color();
  }
}

void monster_update_color( HANDLE output, Monster &mon ) {
  DWORD write_count;
  WORD attr = static_cast<WORD>(mon.color);
  WriteConsoleOutputAttribute( output, &attr, 1, mon.pos.to_coord(), &write_count );
}

void projectile_collision_check() {

  for( auto pit = Projectiles.begin(); pit != Projectiles.end(); ) {
    
    COORD ppos = pit->pos.to_coord();
    bool hit = false;

    for( auto mit = Monsters.begin(); mit != Monsters.end(); ++mit ) {  
      COORD mpos = mit->pos.to_coord();
      if( ppos.X == mpos.X && ppos.Y == mpos.Y ) {
        score += mit->score_multiplier();
        Monsters.erase( mit );
        hit = true;
        break;
      }
    }

    if( hit ) {
      Animations.push_back( Animation(pit->pos.to_coord()) );
      Projectiles.erase( pit );
    }
    else ++pit;
  }
}

bool player_collision_check() {

  for( Monster &m: Monsters ) {
    COORD mpos = m.pos.to_coord();
    if( mpos.X == player.pos.X && mpos.Y == player.pos.Y ) return true;
  }

  return false;
}

int main() {

  //monster_spawn_timer = 0;
  
  HANDLE std_out = GetStdHandle( STD_OUTPUT_HANDLE );
  HANDLE std_in = GetStdHandle( STD_INPUT_HANDLE );
  HANDLE sb_front = CreateConsoleScreenBuffer( GENERIC_READ | GENERIC_WRITE, 0, NULL, CONSOLE_TEXTMODE_BUFFER, NULL );
  HANDLE sb_back = CreateConsoleScreenBuffer( GENERIC_READ | GENERIC_WRITE, 0, NULL, CONSOLE_TEXTMODE_BUFFER, NULL );
  
  CONSOLE_FONT_INFO font_info;
  GetCurrentConsoleFont( std_out, false, &font_info );
  
  font_info.dwFontSize.X = 0;
  font_info.dwFontSize.Y = 24;
  
  CONSOLE_SCREEN_BUFFER_INFO csbi;
  GetConsoleScreenBufferInfo( std_out, &csbi );
  
  screen = csbi.dwSize;
  long screen_area = screen.X * screen.Y;
  
  // HIDE CURSOR
  CONSOLE_CURSOR_INFO cci = { 1, false };
  SetConsoleCursorInfo( sb_back, &cci );
  SetConsoleCursorInfo( sb_front, &cci );
  
  // SET GLOBALS
  screen_output = {0, 0};
  arena = { 65, 30, {5, 5} };
  player = { coord_offset( arena.origin, 18, 10 ), L'\x263b' }; // ☻
  current_level = Level();
  score = 0;
  
  bool game_over = false;
  bool quit = false;
  constexpr int buff_size = 16;
  INPUT_RECORD buff[buff_size];
  DWORD events_read;
  DWORD chars_written;
  
  std::random_device rd;
  std::mt19937 gen(rd());
  std::uniform_int_distribution<> dist(1, 1000);
  //dist(gen) // gets number
  
  auto time_begin = std::chrono::high_resolution_clock::now();
  
  for( ;; ) {
    
    // CHECK FOR INPUT
    if( !PeekConsoleInput( std_in, buff, buff_size, &events_read ) ) {
      std::cout << "PeekConsoleInput failed!\n";
      return 0;
    }

    if( events_read ) {

      // READ INPUT
      if( !ReadConsoleInput( std_in, buff, buff_size, &events_read ) ) {
        std::cout << "ReadConsoleInput failed!\n";
        return 0;
      }

      // HANDLE KEY EVENTS
      for( int i = 0; i < events_read; ++i ) {

        INPUT_RECORD ir = buff[i];
        if( ir.EventType == KEY_EVENT && ir.Event.KeyEvent.bKeyDown ) {

          // HANDLE KEY INPUT
          switch( ir.Event.KeyEvent.wVirtualKeyCode ) {
            case VK_ESCAPE: quit = true; break;
            case VK_LEFT: {
              if( player_move( sb_back, coord_offset(player.pos, -1, 0) ) ) --player.pos.X;
            } break;
            case VK_UP: {
              if( player_move( sb_back, coord_offset(player.pos, 0, -1) ) ) --player.pos.Y;
            } break;
            case VK_RIGHT: {
              if( player_move( sb_back, coord_offset(player.pos, 1, 0) ) ) ++player.pos.X;
            } break;
            case VK_DOWN: {
              if( player_move( sb_back, coord_offset(player.pos, 0, 1) ) ) ++player.pos.Y;
            } break;
          }

          if( Projectiles.size() < projectile_max ) {
            switch( ir.Event.KeyEvent.wVirtualKeyCode ) {
              case 'A': {
                projectile_spawn( sb_back, coord_offset(player.pos, -1, 0), {-1, 0}, 0.2f );
              } break;
              case 'W': {
                projectile_spawn( sb_back, coord_offset(player.pos, 0, -1), {0, -1}, 0.2f );
              } break;
              case 'D': {
                projectile_spawn( sb_back, coord_offset(player.pos, 1, 0), {1, 0}, 0.2f );
              } break;
              case 'S': {
                projectile_spawn( sb_back, coord_offset(player.pos, 0, 1), {0, 1}, 0.2f );
              } break;
            }
          }
        }
      }
    }

    if( quit ) break;

    auto time_end = std::chrono::high_resolution_clock::now();
    auto elapsed = time_end - time_begin;
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(elapsed);

    // SKIP DRAW IF FRAME TIME TOO FAST
    if( ms.count() < 16 ) continue;

    // SPAWN
    if( dist(gen) <= 10 ) monster_spawn();

    // CLEAR SCREEN
    FillConsoleOutputCharacter( sb_back, ' ', screen_area, {0, 0}, &chars_written );
    FillConsoleOutputAttribute( sb_back, FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, screen_area, {0, 0}, &chars_written );

    // DRAW ARENA
    arena_draw( sb_back );

    // WRITE MESSAGES
    // screen_write( sb_back, 
    //   "Projectiles " + std::to_string(Projectiles.size()) + 
    //   " Monsters " + std::to_string(Monsters.size()) +
    //   " Arena [" + std::to_string(arena.origin.X) + ", " + std::to_string(arena.origin.Y) + "]:" +
    //   "[" + std::to_string(arena.origin.X + arena.width-1) + ", " + std::to_string(arena.origin.Y + arena.height-1) + "]"
    // );

    screen_write( sb_back, "Score: " + std::to_string(score) );

    // DRAW
    player_draw( sb_back, player.pos );
    for( Monster &m: Monsters ) monster_draw( sb_back, m );
    for( Projectile &p: Projectiles ) projectile_draw( sb_back, p );

    // ADVANCE
    for( auto it = Projectiles.begin(); it != Projectiles.end(); ) {
      if( projectile_move( sb_back, *it ) ) {
        ++it;
      } else {
        Projectiles.erase(it);
      }
    }

    for( Monster &m: Monsters ) {
      m.life_time += 1;
      monster_seek_player( sb_back, m );
      monster_move(sb_back, m);
      //monster_update_color( sb_back, m );
    }

    // COLLISIONS
    projectile_collision_check();
    if( player_collision_check() ) {
      game_over = true;
      break;
    }

    // ANIMATIONS (SEEMS TO PLAY QUICKER THAN UPDATE TICK)
    for( auto it = Animations.begin(); it != Animations.end(); ) {
      if( it->frame_current > Animation::frame_count-1 ) {
        Animations.erase( it );
      } else {
        animation_draw( sb_back, *it );
        ++(it->frame_current);
        ++it;
      }
    }

    // SWAP BUFFERS
    SetConsoleActiveScreenBuffer( sb_back );
    std::swap( sb_front, sb_back );

    time_begin = std::chrono::high_resolution_clock::now();
    screen_output = {0, 0};

  }

  if( game_over ) {
    SetConsoleActiveScreenBuffer( std_out );
    //WriteConsole( std_out, )
    std::cout << "******************************" << std::endl;
    std::cout << "** GAME OVER                **" << std::endl;
    std::cout << "** -----------------------  **" << std::endl;
    std::cout << "** SCORE  " + std::to_string(score) << std::endl;
    std::cout << "******************************" << std::endl;
  }

  return 0;
}