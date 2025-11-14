#include <string>
#include <vector>


class Level {
  
  wchar_t wall_solid = L'\x2588';
  int level_index = 0;
  std::vector<std::wstring> current_level;
  std::vector<std::vector<std::wstring>> levels;

  void level_data_load() {

    std::vector<std::wstring> level_1 {   
      L"      @                         @                                ",
      L"      @                         @                                ",
      L"      @                         @                                ",
      L"                                @                                ",
      L"                                                                 ",
      L"                                                                 ",
      L"                                @                                ",
      L"                                @                                ",
      L"                                @                                ",
      L"                                @                                ",
      L"                      @@@@@@@@@@@                                ",
      L"                      @@@@@@@@@@@                                ",
      L"                      @@@@@@@@@@@                                ",
      L"                      @@@@@@@@@@@                                ",
      L"                      @@@@@@@@@@@                                ",
      L"                      @@@@@@@@@@@                                ",
      L"                                                                 ",
      L"                                                                 ",
      L"                                                                 ",
      L"                                                                 ",
      L"                                                                 ",
      L"                                @@@                              ",
      L"                                @@@                              ",
      L"                                @@@                              ",
      L"                                @@@                              ",
      L"                                @@@                              ",
      L"                                @@@                              ",
      L"                                @@@                              ",
      L"                                @@@                              ",
      L"                                @@@                              "
    };

    place_walls( level_1 );
    levels.push_back( level_1 );
  }
  
  void place_walls( std::vector<std::wstring> &lvl ) {
    
    for( int r = 0; r < lvl.size(); ++r ) {
      for( int c = 0; c < lvl[r].size(); ++c ) {
        if( lvl[r][c] == '@' ) lvl[r][c] = wall_solid;
      }
    }
  }

public:
  Level() { 
    level_data_load();
    level_index = 0;
    current_level = levels[0]; 
  }

  std::vector<std::wstring> get_current() {
    return current_level;
  }

  std::vector<std::wstring> get_next() {
    current_level = levels[++level_index];
    return current_level;
  }

};