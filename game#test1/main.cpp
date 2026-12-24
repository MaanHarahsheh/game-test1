// MY FIRST GAME ‎Tuesday, ‎June ‎23, ‎2026, ‏‎10:32:03 PM
#include <iostream>
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <SDL3_image/SDL_image.h>
#include "gameobject.h"
#include "Timer.h"
#include <vector>
#include <glm/glm.hpp>
#include <array>
#include <format>
#include <SDL3_mixer/SDL_mixer.h>
#include <tinyxml2.h>
#include "tmx.h"
#include <filesystem>
#include <sstream>

std::unique_ptr<tmx::Map> tmx::loadMap(const std::string& mapFilePath)
{
	using namespace tinyxml2;
	std::filesystem::path mapPath(mapFilePath);

	tmx::Map* map = nullptr;

	XMLDocument doc;
	doc.LoadFile(mapPath.string().c_str());
	XMLElement* mapDoc = doc.FirstChildElement("map");

	if (mapDoc)
	{
		map = new tmx::Map;
		map->mapWidth = mapDoc->IntAttribute("width");
		map->mapHeight = mapDoc->IntAttribute("height");
		map->tileWidth = mapDoc->IntAttribute("tilewidth");
		map->tileHeight = mapDoc->IntAttribute("tileheight");

		for (XMLElement *child = mapDoc->FirstChildElement(); child != nullptr; child = child->NextSiblingElement())
		{
			if (strcmp(child->Name(), "tileset") == 0)
			{
				int firstgid = child->IntAttribute("firstgid");
				XMLDocument tilesetDoc;
				//auto sourcePath = mapPath.parent_path().append(child->Attribute("source"));
				const char* tsxSource = child->Attribute("source");
				if (!tsxSource) continue;
				std::filesystem::path sourcePath = mapPath.parent_path() / tsxSource;
				tilesetDoc.LoadFile(sourcePath.string().c_str());

				XMLElement *ts = tilesetDoc.FirstChildElement("tileset");
				if (ts) 
				{
					int tileWidth = ts->IntAttribute("tilewidth");
					int tileHeight = ts->IntAttribute("tileheight");
					int count = ts->IntAttribute("tilecount");
					int columns = ts->IntAttribute("columns");
					tmx::TileSet tileSet(firstgid, count, tileWidth, tileHeight, columns);

					for(XMLElement *tile = ts->FirstChildElement("tile"); tile != nullptr; tile = tile->NextSiblingElement("tile"))
					{
						// Process each tile
						Tile newTile;
						newTile.id = tile->IntAttribute("id");

						XMLElement* image = tile->FirstChildElement("image");
						if (image && image->Attribute("source"))
						{
							std::filesystem::path resolved = sourcePath.parent_path() / image->Attribute("source");
							newTile.image.source = resolved.lexically_normal().string();
							newTile.image.width = image->IntAttribute("width");
							newTile.image.height = image->IntAttribute("height");
						}
						tileSet.tiles.push_back(newTile);

						
					}
					map->tileSets.push_back(std::move(tileSet));
				}
			}
			else if(strcmp(child->Name(),"layer")==0)
			{
				tmx::Layer layer;
				layer.name = child->Attribute("name");
				layer.id = child->IntAttribute("id");
				layer.data.reserve(map->mapWidth * map->mapHeight);

				XMLElement* data = child->FirstChildElement("data");
				//std::stringstream dataStream(data->GetText());
				std::stringstream dataStream;
				if (data && data->GetText())
				{
					dataStream << data->GetText();
					for (int i; dataStream >> i;) {
						layer.data.push_back(i);
						if (dataStream.peek() == ',')
							dataStream.ignore();
					}
				}
				for (int i; dataStream >> i;) {
					layer.data.push_back(i);
					if(dataStream.peek() == ',')
						dataStream.ignore();
				}
				map->layers.push_back(std::move(layer));

			}
			else if(strcmp(child->Name(),"objectgroup")==0)
			{
				// Handle layer elements
				tmx::ObjecctGroup layer;
				layer.name = child->Attribute("name");
				layer.id = child->IntAttribute("id");

				for(XMLElement *elem = child ->FirstChildElement("object"); elem !=nullptr; elem = elem->NextSiblingElement("object"))
				{
					// Process each object
					tmx::LayerObject obj;
					obj.id = elem->IntAttribute("id");
					obj.x = elem->FloatAttribute("x");
					obj.y = elem->FloatAttribute("y");

					const char* attrName = elem->Attribute("name");
					if (!attrName) attrName = elem->Attribute("type");
					if (!attrName) attrName = elem->Attribute("class");
					if (attrName)
					{
						obj.type = attrName;
					}
					layer.objects.push_back(obj);
				}
				map->layers.push_back(std::move(layer));
				
			}
		}
		
	}
	return std::unique_ptr<tmx::Map>(map);

}

struct SDLState
{
	SDL_Window* win;// SDL_Window is a struct that represents a window in SDL. It contains information about the window's size, position, and other properties.
	SDL_Renderer* rend;// SDL_Renderer is a struct that represents a rendering context. It is used to render graphics to the window.
	MIX_Mixer* mixer;
	MIX_Track* track;
	int width, height, logW, logH;
	const bool* keys;
	bool fullscreen;
	
	SDLState() : keys(SDL_GetKeyboardState(nullptr))
	{	
		win = nullptr;
		rend = nullptr;
		mixer = nullptr;
		track = nullptr;
		fullscreen = false;
	}

};


const size_t LAYER_IDX_LEVEL = 0;
const size_t LAYER_IND_CHARACTERS = 1;	
const int MAP_ROWS = 5;
const int MAP_COLS = 50;
const int TILE_SIZE = 32;

struct GameState
{
	//std::array<std::vector<GameObject>, 2> layers;
	//std::vector<GameObject> backgroundTiles;
	//std::vector<GameObject> foregroundTiles;
	//std::vector<GameObject> bullets;
	//int playerIndex;
	std::vector<std::vector<GameObject>> layers;
	std::vector<GameObject> bullets;
	int playerLayer = 0, playerIndex;

	SDL_FRect mapViewport;
	float cludeCroll, treeCroll;
	bool debugMode;

	GameState(const SDLState &state)
	{
		playerIndex = -1;
		mapViewport = { 0, 0, (float)state.logW, (float)state.logH };
		cludeCroll = treeCroll  = 0;
		debugMode = false;
	}

	GameObject &player()
	{
		return layers[playerLayer][playerIndex];
	}
	
};
struct TileSetTextures
{
	int firstGid;
	std::vector<SDL_Texture*> textures;
};

struct resources {

	const int ANIM_PLAYER_IDLE = 0;
	const int ANIM_PLAYER_RUN = 1;
	const int ANIM_PLAYER_SLIDE = 2;
	const int ANIM_PLAYER_SHOOT = 3;
	const int ANIM_PLAYER_SLIDE_SHOOT = 4;
	std::vector<Animation> PlyerAnims;
	const int ANIM_BULLET_MOVING = 0;
	const int ANIM_BULLET_HIT = 1;
	std::vector<Animation> BulletAnims;
	const int ANIM_ENEMY_IDLE = 0;
	const int ANIM_ENEMY_RUN = 1;
	const int ANIM_ENEMY_DIY = 2;
	const int ANIM_ENEMY_IDLE_HIT = 3;
	const int ANIM_ENEMY_RUN_HIT = 4;
	std::vector<Animation> enemyAnims;

	std::vector<TileSetTextures> tileSetTextures;
	std::unique_ptr<tmx::Map> map;	


	std::vector<SDL_Texture *> textures;
	SDL_Texture *texIdle ,*texRun, *texBrick , *texGrass, *texGround, *texPanel, *texSlide, *texsky, *textree, *texclude, *texBullet, *texBulletHit, *texShoot, *texRunShoot, *texSlideShoot, *texEnemy,
	*texEnemyHit, *texEnemyRun, *texEnemyRunHit, *texEnemyDiy;
	
	std::vector<MIX_Audio*> audios;
	MIX_Audio *audioShoot, *audioShootHit, *audioShootEnemy, *music;
	

	SDL_Texture* loadTexture(SDL_Renderer* renderer, const std::string& filepath)// SDL_Texture is a struct that represents a texture in SDL. It contains information about the texture's size, format, and other properties.
	{
		SDL_Texture* tex = IMG_LoadTexture(renderer, filepath.c_str());// IMG_LoadTexture loads an image file and creates a texture from it. The first parameter is the renderer, and the second parameter is the path to the image file. It returns a pointer to the texture, or nullptr if it fails.
		if (!tex)
		{
			SDL_Log("Failed to load texture [%s]: %s", filepath.c_str(), SDL_GetError());
			return nullptr;
		}
		SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_NEAREST);//SDL_Texture vs SDL_Surface SDL_Texture is a GPU resource that can be rendered to the screen, while SDL_Surface is a CPU resource that can be manipulated in memory. SDL_Texture is more efficient for rendering, while SDL_Surface is more flexible for image manipulation.
		textures.push_back(tex);// SDL_SetTextureScaleMode sets the scaling mode for the texture. SDL_SCALEMODE_NEAREST means that the texture will be scaled using nearest-neighbor interpolation, which is a fast but low-quality method. It is a good practice to set the scaling mode to match the desired visual style of the game.
		return tex;
	}

	MIX_Audio* loadAudio(MIX_Mixer* mixer,const std::string& filepath,bool prede)
	{
		MIX_Audio* audio = MIX_LoadAudio(mixer,filepath.c_str(),prede);
		audios.push_back(audio);
		return audio;
	}

	void loadTile(SDLState &state)
	{
		// Load tile textures
		map = tmx::loadMap("resource/gameTiles#test1/smallmap.tmx");//problme
		if (!map)
		{	
			SDL_Log("Failed to load map: %s");
			return;
		}
		for (tmx::TileSet &tileSet : map->tileSets) 
		{
			TileSetTextures tst;
			tst.firstGid = tileSet.firstgid;
			tst.textures.reserve(tileSet.tiles.size());

			for (tmx::Tile& tile : tileSet.tiles) 
			{
				const std::string imagePath = "resource/" + std::filesystem::path(tile.image.source).filename().string();
				tst.textures.push_back(loadTexture(state.rend, imagePath));
			}
			tileSetTextures.push_back(std::move(tst));
		}
	}

	void load(SDLState &State)
	{
		

		PlyerAnims.resize(5);
		PlyerAnims[ANIM_PLAYER_IDLE] = Animation(4, 2.6f);
		PlyerAnims[ANIM_PLAYER_RUN] = Animation(4, 0.5f);
		PlyerAnims[ANIM_PLAYER_SLIDE] = Animation(1, 0.2f);
		PlyerAnims[ANIM_PLAYER_SHOOT] = Animation(4, 0.5f);
		PlyerAnims[ANIM_PLAYER_SLIDE_SHOOT] = Animation(1, 4.0f);

		enemyAnims.resize(5);
		enemyAnims[ANIM_ENEMY_IDLE] = Animation(4, 2.2f);
		enemyAnims[ANIM_ENEMY_RUN] = Animation(4, 1.5f);
		enemyAnims[ANIM_ENEMY_DIY] = Animation(4, 1.5f);
		enemyAnims[ANIM_ENEMY_IDLE_HIT] = Animation(4, 0.5f);
		enemyAnims[ANIM_ENEMY_RUN_HIT] = Animation(4, 1.5f);

		BulletAnims.resize(2);
		BulletAnims[ANIM_BULLET_MOVING] = Animation(4, 0.2f);
		BulletAnims[ANIM_BULLET_HIT] = Animation(2, 0.4f);

		texIdle = loadTexture(State.rend, "resource/CatG2.png");
		texRun = loadTexture(State.rend, "resource/run1.png");
		texSlide = loadTexture(State.rend, "resource/slide6.png");
		texShoot = loadTexture(State.rend, "resource/idelshoot2.png");
		texRunShoot = loadTexture(State.rend, "resource/runshoot1.png");
		texSlideShoot = loadTexture(State.rend, "resource/slideshoot.png");
		
		texEnemy = loadTexture(State.rend, "resource/rat1.png");
		texEnemyRun = loadTexture(State.rend, "resource/ratRun.png");
		texEnemyDiy = loadTexture(State.rend, "resource/ratDy3.png");
		texEnemyHit = loadTexture(State.rend, "resource/ratHIt.png");
		texEnemyRunHit = loadTexture(State.rend, "resource/ratRunHit.png");

		texBrick = loadTexture(State.rend, "resource/brick.png");
		texGrass = loadTexture(State.rend, "resource/grass.png");
		texGround = loadTexture(State.rend, "resource/ground.png");
		texPanel = loadTexture(State.rend, "resource/panel.png");

		texsky = loadTexture(State.rend, "resource/Sky.png");
		textree = loadTexture(State.rend, "resource/tree8.png");
		texclude = loadTexture(State.rend, "resource/clude7.png");
		
		texBullet = loadTexture(State.rend, "resource/bullet3.png");
		texBulletHit = loadTexture(State.rend, "resource/bulletHit.png");
		

		audioShoot = loadAudio(State.mixer, "resource/Shoot1.wav" , true);
		audioShootHit = loadAudio(State.mixer, "resource/ShootHit.wav" , true);
		audioShootEnemy = loadAudio(State.mixer, "resource/ShootEnemy.wav", true);

		music = loadAudio(State.mixer, "resource/music.mp3" ,false);
		MIX_SetTrackAudio(State.track, music);
	}

	void unload()
	{
		for (SDL_Texture* tex: textures)
		{
			SDL_DestroyTexture(tex);
		}
		for (MIX_Audio * audio: audios)
		{
			MIX_DestroyAudio(audio);
		}
	}


};

void cleanup(SDLState& state);
void drawObject(const SDLState& state, const GameState& gs, GameObject& obj, float width, float height, float Dwidth, float Dheight, float deltaTime);
bool initialize(SDLState& state);
void update(const SDLState& state, GameState& gs,const resources& res,  GameObject& obj, float deltaTime);
void createTiles(const SDLState& state, GameState& gs, const resources& res);
void checkCollision(const SDLState& state, GameState& gs, const resources& res, GameObject& a, GameObject& b, float deltaTime);
void handleKeyInput(const SDLState& state, GameState& gs, GameObject& obj, SDL_Scancode key, bool KeyDown);
void drawParalaxBackground(SDL_Renderer* renderer, SDL_Texture* tex, float xVelocity, float& scrollPso, float scrollFactor, float daltaTime);

	

int main(int argc, char* argv[])
{
	SDLState state;
	state.width = 1600;
	state.height = 900;
	state.logW = 640;
	state.logH = 360;

	if (!initialize(state))
	{
		return 1;
	}

	//load game assets
	resources res;
	res.loadTile(state);
	res.load(state);
	
	//setup game data
	GameState gs(state);
	createTiles(state, gs, res);
	if (!res.map || gs.playerIndex < 0)
	{
		SDL_Log("Map failed to load or Player object was not found in TMX!");
		return 1;
	}
	uint64_t prevTime = SDL_GetTicks();

	MIX_SetTrackGain(state.track, 1.0f / 3.0f);
	
	SDL_PropertiesID props = SDL_CreateProperties();
	SDL_SetNumberProperty(props, MIX_PROP_PLAY_LOOPS_NUMBER, -1);   // -1 = loop forever
	MIX_PlayTrack(state.track, props);
	SDL_DestroyProperties(props);


	// Main loop
	bool run = true;
	while (run)
	{
		uint64_t nowTime = SDL_GetTicks();// SDL_GetTicks returns the number of milliseconds since the SDL library was initialized. It is used to measure time intervals and control the frame rate of the game.
		float deltaTime = (nowTime - prevTime) / 1000.0f;
		if (deltaTime > 0.05f)
		{
			deltaTime = 0.05f;
		}

		SDL_Event event{ 0 };// SDL_Event is a union that can hold any event type. The { 0 } initializes the event to zero, which is a good practice to avoid undefined behavior.
		while (SDL_PollEvent(&event))// SDL_PollEvent returns 1 if there is an event in the queue, and 0 if there are no events. It also removes the event from the queue.
		{
			switch (event.type)//event.type is an enum that represents the type of event. It can be SDL_EVENT_QUIT, SDL_EVENT_KEYDOWN, SDL_EVENT_KEYUP, etc.
			{
				case SDL_EVENT_QUIT: // If the event is SDL_EVENT_QUIT, set run to false to exit the main loop.
				{	
					run = false;
					break; 
				}
				case SDL_EVENT_WINDOW_RESIZED:
				{
					state.width = event.window.data1;//event.window.data1 is the new width of the window.
					state.height = event.window.data2;//event.window.data2 is the new height of the window.
					break;
				}
				case SDL_EVENT_KEY_DOWN:
				{
					handleKeyInput(state, gs, gs.player(), event.key.scancode, true);//event.key.scancode is the SDL_Scancode of the key that was pressed. It is an enum that represents the physical location of the key on the keyboard.
					break;
				}
				case SDL_EVENT_KEY_UP:
				{
					handleKeyInput(state, gs, gs.player(), event.key.scancode, false);
					if (event.key.scancode == SDL_SCANCODE_F12)
					{
						gs.debugMode = !gs.debugMode;
					}
					if (event.key.scancode == SDL_SCANCODE_F11)
					{
						state.fullscreen = !state.fullscreen;
						SDL_SetWindowFullscreen(state.win, state.fullscreen);
					}
					break;
				}

				
				
			}
		}

		//handle movement old
		/*float moveAmount = 0;
		if (Keys[SDL_SCANCODE_A])
		{
			moveAmount += -75.0f;//SDL_SCANCODE_A is the scancode for the A key. If the A key is pressed, set moveAmount to -75.0f to move left.
			flipHorizontal = false;
		}
		 if (Keys[SDL_SCANCODE_D])
		{
			moveAmount += 75.0f;//SDL_SCANCODE_D is the scancode for the D key. If the D key is pressed, set moveAmount to 75.0f to move right.
			flipHorizontal = true;
		}
		playerX += moveAmount * deltaTime ;*/

		//update opjects
		for (auto& layer : gs.layers)
		{
			for (GameObject& obj : layer)
			{
				update(state, gs, res, obj, deltaTime);
				
			}
		}

		//update bullets
		for (GameObject& bullet : gs.bullets)
		{
			update(state, gs, res, bullet, deltaTime);
			
		}

		// calculate viewport position 
		gs.mapViewport.x = (gs.player().position.x + TILE_SIZE / 2) - gs.mapViewport.w / 2;// center the viewport on the player need be done before the draw call to ensure the player is centered in the viewport.

		//perform drawing operations here
		SDL_SetRenderDrawColor(state.rend, 10, 100, 120, 255);// SDL_SetRenderDrawColor sets the color used for drawing operations. The parameters are the renderer, and the red, green, blue, and alpha values of the color.
		SDL_RenderClear(state.rend);// SDL_RenderClear clears the current rendering target with the drawing color. It is a good practice to clear the renderer before drawing anything to avoid artifacts from previous frames.

		//draw background imges
		SDL_RenderTexture(state.rend, res.texsky, nullptr, nullptr);
		//SDL_RenderTexture(state.rend, res.texclude, nullptr, nullptr);
		drawParalaxBackground(state.rend, res.texclude, gs.player().velocity.x, gs.cludeCroll, 0.1f, deltaTime);
		drawParalaxBackground(state.rend, res.textree, gs.player().velocity.x, gs.treeCroll, 0.5f, deltaTime);

		//draw background tiles
		//for (GameObject& obj : gs.backgroundTiles) {
		//	SDL_FRect dst = {
		//		.x = obj.position.x - gs.mapViewport.x,.y = obj.position.y,
		//		.w =static_cast<float>(obj.texture->w),
		//		.h = static_cast<float>(obj.texture->h)
		//		
		//	};
		//	SDL_RenderTexture(state.rend, obj.texture, nullptr, &dst);
		//}

		//draw objectTiles
		//for (auto &layer : gs.layers) {
		//	for (GameObject &obj : layer) {
		//		drawObject(state, gs, obj, res.map->tileWidth, res.map->tileHeight, res.map->tileWidth, res.map->tileHeight, deltaTime);
		//	}
		//}


		//draw objects
		for (auto &layer : gs.layers)
		{
			for (GameObject &obj : layer)
			{	
				// Draw each game object
				if (obj.type == ObjectType::player)
				{
					drawObject(state, gs, obj, 262.0f, 473.0f,TILE_SIZE,TILE_SIZE, deltaTime);
				}
				else if (obj.type == ObjectType::enemy)
				{
					drawObject(state, gs, obj, 339.0f, 384.0f, TILE_SIZE, TILE_SIZE, deltaTime);
				}
				else /*if (obj.type == ObjectType::level)*/
				{
					drawObject(state, gs, obj,TILE_SIZE,TILE_SIZE,TILE_SIZE,TILE_SIZE, deltaTime);
				}
				
				
			}
		}

		//draw bullets
		for (GameObject &bullet:gs.bullets)
		{
			if (bullet.data.bullet.state != BulletState::inactive)
			{
				drawObject(state, gs, bullet, 45, 27, 8, 6, deltaTime);
			}
			
		}

		//draw background tiles
		//for (GameObject& obj : gs.foregroundTiles) {
		//	SDL_FRect dst = {
		//		.x = obj.position.x - gs.mapViewport.x,.y = obj.position.y,
		//		.w = static_cast<float>(obj.texture->w),
		//		.h = static_cast<float>(obj.texture->h)

		//	};
		//	SDL_RenderTexture(state.rend, obj.texture, nullptr, &dst);
		//}

		if (gs.debugMode)
		{
			//display some debug info
			SDL_SetRenderDrawColor(state.rend, 255, 255, 255, 255); 
			SDL_RenderDebugText(state.rend, 5, 5,std::format("S: {}, B:{}, G: {}, V.Y: {}, V.X: {}", static_cast<int>(gs.player().data.player.state), gs.bullets.size(), gs.player().grounded, gs.player().velocity.y,gs.player().velocity.x).c_str());
			
		}
		
		

		//swap buffers 
		                              //it is a good practice to clear the renderer before drawing anything to avoid artifacts from previous frames.
		SDL_RenderPresent(state.rend);// SDL_RenderPresent updates the screen with any rendering performed since the previous call. It is a good practice to call this function after all drawing operations are done to avoid flickering.
		prevTime = nowTime;
	}



	res.unload();
	cleanup(state);
	return 0;
}





bool initialize(SDLState& state)
{
	bool initSuccess = true;

	// Initialize SDL
	if (!SDL_Init(SDL_INIT_VIDEO))// SDL_Init returns 0 on success, and a negative error and SDL_INIT_VIDEO is a flag that initializes the video subsystem of SDL. If SDL_Init returns a non-zero value, it means that the initialization failed.
	{
		SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Error", "Failed to initialize SDL", NULL);
		cleanup(state);
		initSuccess = false;
		return false;
	}

	// Create a window

	state.win = SDL_CreateWindow("SDL3 Demo", state.width, state.height, SDL_WINDOW_RESIZABLE);
	if (!state.win)
	{
		SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, "Error", "ERROR Creating window", state.win);
		cleanup(state);
		initSuccess = false;
		return false;
	}

	//Create a renderer
	state.rend = SDL_CreateRenderer(state.win, nullptr);// SDL_CreateRenderer creates a rendering context for the window. The second parameter is the index of the rendering driver to use, and nullptr means to use the first available driver.
	if (!state.rend)
	{
		SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, "Error", "ERROR Creating renderer", state.win);
		cleanup(state);
		return false;
	}
	SDL_SetRenderVSync(state.rend, 1);// SDL_SetRenderVSync sets the vertical sync for the renderer. If vsync is enabled, the renderer will wait for the vertical retrace before presenting the rendered image to the screen. This can help reduce screen tearing and improve visual quality.

	//configure presentation
	SDL_SetRenderLogicalPresentation(state.rend, state.logW, state.logH, SDL_LOGICAL_PRESENTATION_LETTERBOX);// SDL_RenderSetLogicalSize sets the logical size of the rendering context. This means that all drawing operations will be scaled to fit the specified width and height, regardless of the actual size of the window. It is a good practice to set the logical size to match the window size to avoid distortion.

	if (!MIX_Init())
	{
		SDL_Log("MIX_Init failed: %s", SDL_GetError());
		SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, "Error", "ERROR MIXER", state.win);
		cleanup(state);
		initSuccess = false;
		
	}
	state.mixer = MIX_CreateMixerDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);
	if (!state.mixer)
	{
		SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, "Error", SDL_GetError(), state.win);
		cleanup(state);
		return false;
	}

	state.track = MIX_CreateTrack(state.mixer);
	if (!state.track)
	{
		SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, "Error", SDL_GetError(), state.win);
		cleanup(state);
		return false;
	}

	return initSuccess;
}

void drawObject(const SDLState& state, const GameState& gs, GameObject& obj, float width, float height, float Dwidth, float Dheight, float deltaTime)
{
	const float spriteSize = 158;
	//const float framXPsitions[4] = { 0, 215, 415, 615 };//framXPsitions is an array that holds the x positions of the frames in the sprite sheet. The values are calculated by multiplying the frame index by the frame width (222).
	float srcX = obj.currenAnimation != -1 ? obj.animations[obj.currenAnimation].curentFrame() * width : (obj.spriteFrame - 1) * width;

	SDL_FRect src{// SDL_FRect is a struct that represents a rectangle with floating-point coordinates. It contains the x and y coordinates of the top-left corner, and the width and height of the rectangle.
		.x = srcX,   //there is no need for it becuse the image is as big as the texture, but if you want to use a portion of the texture, you can specify the coordinates and size of the rectangle.
		.y = 0,
		.w =  width,//158
		.h = height,//283.0f

	};
	SDL_FRect dst{//dst is the destination rectangle, which specifies where to draw the texture on the screen. It contains the x and y coordinates of the top-left corner, and the width and height of the rectangle.
		.x = obj.position.x - gs.mapViewport.x,
		.y = obj.position.y,
		.w = Dwidth,
		.h = Dheight,
	};

	SDL_FlipMode flip = obj.direction == 1 ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE;
	if(!obj.shouldFlash)
	{
		//SDL_RenderTexture(state.rend, idletex,nullptr, &dst);// SDL_RenderTexture copies a portion of the texture to the current rendering target. The first parameter is the renderer, the second parameter is the texture, the third parameter is the source rectangle (nullptr means to use the entire texture), and the fourth parameter is the destination rectangle (nullptr means to use the entire rendering target).
		SDL_RenderTextureRotated(state.rend, obj.texture, &src, &dst, 0, nullptr, flip);
	}
	else
	{	
		//flash the object wiht red color
		SDL_SetTextureColorModFloat(obj.texture, 2.5f, 1.0f, 1.0f);//set the color modulation of the texture to make it flash red. The first parameter is the texture, and the next three parameters are the red, green, and blue color multipliers. A value of 1.0 means no change, while values greater than 1.0 increase the intensity of that color channel.
		SDL_RenderTextureRotated(state.rend, obj.texture, &src, &dst, 0, nullptr, flip);
		SDL_SetTextureColorModFloat(obj.texture, 1.0f, 1.0f, 1.0f);//reset the color modulation of the texture to its original state. This is important to avoid affecting other objects that use the same texture.
		if (obj.flashTimer.step(deltaTime))
		{
			obj.shouldFlash = false;
		}
	}
	
	if (gs.debugMode)
	{
		SDL_FRect rectA{
			.x = obj.position.x + obj.collider.x - gs.mapViewport.x,
			.y = obj.position.y + obj.collider.y,
			.w = obj.collider.w,
			.h = obj.collider.h,
		};
		SDL_FRect sensor{
			.x = obj.position.x + obj.collider.x + ((1.0f * 2.0f) / 2.0f) - gs.mapViewport.x,
			.y = obj.position.y + obj.collider.y + obj.collider.h,
			.w = obj.collider.w - (1.0f * 2.0f),.h = 1,
		};
		SDL_SetRenderDrawBlendMode(state.rend, SDL_BLENDMODE_BLEND);
		SDL_SetRenderDrawColor(state.rend, 255, 0, 0, 155);
		SDL_RenderFillRect(state.rend, &rectA);
		SDL_SetRenderDrawColor(state.rend, 0, 0, 255, 255);
		SDL_RenderFillRect(state.rend, &sensor);
		SDL_SetRenderDrawBlendMode(state.rend, SDL_BLENDMODE_NONE);
	}
}
void update (const SDLState &state, GameState &gs,const resources &res,GameObject &obj, float deltaTime)
{
	// Draw each game object
	if (obj.currenAnimation != -1)
	{
		obj.animations[obj.currenAnimation].step(deltaTime);
	}

	if (obj.dynamic && !obj.grounded)
	{
		//apply gravity
		obj.velocity += glm::vec2(0, 500) * deltaTime;
	}
	float currentDirection = 0;
	if (obj.type == ObjectType::player)
	{
		
		if (state.keys[SDL_SCANCODE_A])
		{
			currentDirection += -1;
		}
		if (state.keys[SDL_SCANCODE_D])
		{
			currentDirection += 1;
		}
		

		Timer &weaponTimer = obj.data.player.weaponTimer;
		weaponTimer.step(deltaTime);
		const auto handleShooting = [&state, &gs, &res, &obj, &weaponTimer]( SDL_Texture *tex, SDL_Texture *shootTex, int animIndex, int shootAnimIndex)
		{	
			//set shooting tex/anim
			obj.texture = shootTex;
			obj.currenAnimation = shootAnimIndex;

			if (state.keys[SDL_SCANCODE_J])
			{
				if (weaponTimer.isTimeout())
				{
					weaponTimer.reset();
					//spawn some bullets
					GameObject bullet;
					bullet.data.bullet = bulletData();
					bullet.type = ObjectType::bullet;
					bullet.direction = gs.player().direction;
					bullet.texture = res.texBullet;
					bullet.currenAnimation = res.ANIM_BULLET_MOVING;
					bullet.collider = SDL_FRect{
						.x = 0,.y = 0,
						.w = 8,
						.h = 6
					};
					const int yVariation = 20;
					const float yVelocity = SDL_rand(yVariation) - yVariation / 2.0f;
					bullet.velocity = glm::vec2(obj.velocity.x + 200.0f * obj.direction, yVelocity);
					bullet.maxSpeedX = 1000.0f;
					bullet.animations = res.BulletAnims;

					const float left = 9;
					const float right = 24;
					const float t = (obj.direction + 1) / 2.0f;
					const float xOffset = (left + right * t) * obj.direction;//lERP between left and right based on direction
					bullet.position = glm::vec2(obj.position.x + xOffset, obj.position.y + TILE_SIZE / 2 );
					
					//look for an inactive slot and overwrite it with the new bullet
					bool foundInactive = false;
					for (int i = 0; i < gs.bullets.size() && !foundInactive; i++)
					{
						if(gs.bullets[i].data.bullet.state == BulletState::inactive)
						{
							foundInactive = true;
							gs.bullets[i] = bullet;
						}
					}
					//if no inactive slot was found, add the bullet to the end of the vector
					if (!foundInactive)
					{
						gs.bullets.push_back(bullet);
					}
					MIX_SetMixerGain(state.mixer, 0.05f);
					MIX_PlayAudio(state.mixer, res.audioShoot);
					MIX_SetMixerGain(state.mixer, 1.00f);
				}

			}
			else
			{
				obj.texture = tex;
				obj.currenAnimation = animIndex;
			}
		};

		switch (obj.data.player.state)
		{
			case PlayerState::IDLE:
			{
				if (currentDirection)//switch to running
				{
					obj.data.player.state = PlayerState::running;

				}
				else
				{
					if (obj.velocity.x) {
						const float face = obj.velocity.x > 0 ? -1.5f : 1.5f;
						float amount = face * obj.acceleration.x * deltaTime;
						if (std::abs(obj.velocity.x) < std::abs(amount))
						{
							obj.velocity.x = 0;
						}
						else {
							obj.velocity.x += amount;
						}
					}
				}
				
				handleShooting( res.texIdle, res.texShoot, res.ANIM_PLAYER_IDLE, res.ANIM_PLAYER_SHOOT);
				/*obj.texture = res.texIdle;
				obj.currenAnimation = res.ANIM_PLAYER_IDLE;*/
				break;
			}
				
			case PlayerState::running:
			{
				if (!currentDirection)//swich to idle
				{
					obj.data.player.state = PlayerState::IDLE;

				}
				
				//moving in opposite direction of velocity, sliding!
				if (obj.velocity.x * obj.direction <0 && obj.grounded)
				{
					handleShooting( res.texSlide, res.texSlideShoot, res.ANIM_PLAYER_SLIDE, res.ANIM_PLAYER_SLIDE_SHOOT);
					/*obj.texture = res.texSlide;
					obj.currenAnimation = res.ANIM_PLAYER_SLIDE;*/
				}
				else
				{
					handleShooting(res.texRun, res.texRunShoot, res.ANIM_PLAYER_RUN, res.ANIM_PLAYER_RUN);//we use the same index to avoid to have sincrunized animations, but we can use different indexes if we want to have different animations for shooting and running.
					/*obj.texture = res.texRun;
					obj.currenAnimation = res.ANIM_PLAYER_RUN;*/
				}
				break;
			}
			case PlayerState::JUMPING:
			{
				handleShooting(res.texRun, res.texRunShoot, res.ANIM_PLAYER_RUN, res.ANIM_PLAYER_RUN);
				
				break;
			}	
		}
	}
	else if (obj.type == ObjectType::bullet)
	{
		switch (obj.data.bullet.state)
		{
			case BulletState::moving:
			{
				if (obj.position.x - gs.mapViewport.x < 0 || obj.position.x - gs.mapViewport.x > state.logW || obj.position.y - gs.mapViewport.y < 0 || obj.position.y - gs.mapViewport.y > state.logH )
				{
					obj.data.bullet.state = BulletState::inactive;
				}
				break;
			}
			case BulletState::coliding:
			{
				if (obj.animations[obj.currenAnimation].isDonne())
				{
					obj.data.bullet.state = BulletState::inactive;
				}
				break;
			}
		}
		
	}
	else if (obj.type == ObjectType::enemy)
	{
		switch (obj.data.enemy.state)
		{
			case EnemyState::shambling:
			{
				glm::vec2 playerDir = gs.player().position - obj.position;
				if (glm::length(playerDir) < 100)
				{
					obj.texture = res.texEnemyRun;
					obj.currenAnimation = res.ANIM_ENEMY_RUN;
					currentDirection = playerDir.x < 0 ? -1 : 1;
					obj.acceleration = glm::vec2(40, 0);
				}
				else
				{
					obj.texture = res.texEnemy;
					obj.currenAnimation = res.ANIM_ENEMY_IDLE;
					obj.acceleration = glm::vec2(0, 0);
					obj.velocity.x = 0;
				}
				break;
			}
			case EnemyState::damaged:
			{
				if (obj.data.enemy.damagedTimer.step(deltaTime))
				{
					obj.data.enemy.state = EnemyState::shambling;
					if (obj.velocity.x || obj.velocity.y)
					{
						obj.texture = res.texEnemyRun;
						obj.currenAnimation = res.ANIM_ENEMY_RUN;
					}
					else
					{
						obj.texture = res.texEnemy;
						obj.currenAnimation = res.ANIM_ENEMY_IDLE;
					}
				}
				break;
				
			}
			case EnemyState::dead:
			{
				obj.velocity.x = 0;
				if (obj.currenAnimation != -1 && obj.animations[obj.currenAnimation].isDonne())
				{
					obj.currenAnimation = -1;
					obj.spriteFrame = 4;
				}
				if (obj.currenAnimation == -1 && obj.data.enemy.respawnTimer.step(deltaTime))
				{
					// Only respawn when the player is not standing right on the spawn point
					if (glm::length(gs.player().position - obj.data.enemy.spawnPosition) > 120.0f)
					{
						obj.data.enemy.respawnTimer.reset();
						obj.data.enemy.state = EnemyState::shambling;
						obj.data.enemy.healthPoints = EnemyData().healthPoints; // Restore default HP
						obj.position = obj.data.enemy.spawnPosition;
						obj.velocity = glm::vec2(0.0f, 0.0f);
						obj.grounded = false;
						obj.shouldFlash = false;
						obj.animations = res.enemyAnims; // Resets ANIM_ENEMY_DIY so it plays on next death
						obj.texture = res.texEnemy;
						obj.currenAnimation = res.ANIM_ENEMY_IDLE;
					}
				}
				break;
			}
		}
	}

	if (currentDirection)
	{
		obj.direction = currentDirection;
	}

	//add acceeration and velocity
	obj.velocity += currentDirection * obj.acceleration * deltaTime;
	if (std::abs(obj.velocity.x) > obj.maxSpeedX)
	{
		
		obj.velocity.x = currentDirection * obj.maxSpeedX;
	}
	//add velocity to position
	obj.position += obj.velocity * deltaTime;

	//handle collisions detection
	bool foundGround = false;
	for (auto &layer : gs.layers)
	{
		for (GameObject &b : layer)
		{
			if (&obj != &b)
			{
				checkCollision(state, gs, res, obj, b, deltaTime);

				if (b.type == ObjectType::level)
				{
					// grounded secsor
					float const static edgeOffset = 1.0f;
					SDL_FRect sensor{
						.x = obj.position.x + obj.collider.x + ((edgeOffset * 2.0f) / 2.0f),
						.y = obj.position.y + obj.collider.y + obj.collider.h,
						.w = obj.collider.w - (edgeOffset * 2.0f),.h = 1,
					};
					SDL_FRect bG{
						.x = b.position.x + b.collider.x,
						.y = b.position.y + b.collider.y,
						.w = b.collider.w,
						.h = b.collider.h,
					};
					SDL_FRect rectC = { 0 };
					/*if (SDL_HasRectIntersectionFloat(&sensor, &bG))
					{
						foundGround = true;
					}*/
					if (SDL_GetRectIntersectionFloat(&sensor, &bG, &rectC))
					{
						foundGround = true;
					}
				}
				
			}
		}
	}
	if (obj.grounded != foundGround)
	{
		
		//switching grounded state
		obj.grounded = foundGround;
		if (obj.grounded && obj.type == ObjectType::player)
		{
			obj.data.player.state = PlayerState::running;
		}
	}
	if (obj.grounded && obj.type == ObjectType::player && obj.velocity.y >= 0)//for the jummping problem
	{
		if (obj.data.player.state == PlayerState::JUMPING)
		{
			obj.data.player.state = PlayerState::running;
		}
	}

	
	
}

void collisionResponse(const SDLState& state, GameState& gs, const resources& res, SDL_FRect& rectA, SDL_FRect& rectB,
	SDL_FRect& rectC, GameObject& a, GameObject& b, float deltaTime)
{
	const auto genericResponse = [&]()
	{
			if (rectC.w < rectC.h)
			{
				// Horizontal collision

				if (rectA.x > rectB.x) {
					a.position.x += rectC.w; // Push Right
				}
				else if (rectA.x < rectB.x) {
					a.position.x -= rectC.w; // Push Left
				}
				a.velocity.x = 0;
			}
			else if (rectC.w > rectC.h)
			{
				// Vertical collision
				if (rectA.y < rectB.y)
				{
					// Player is ABOVE the tile (hitting the floor)
					a.position.y -= rectC.h;
					if (a.velocity.y > 0) a.velocity.y = 0; // Only stop velocity if falling
				}
				else /*if (rectA.y > rectB.y)*/
				{
					// Player is BELOW the tile (hitting a ceiling)
					a.position.y += rectC.h;
					if (a.velocity.y < 0) a.velocity.y = 0; // Only stop velocity if jumping
				}
			}
	};
	if (a.type == ObjectType::player)
	{
		switch (b.type)
		{
			case ObjectType::level:
			{
				genericResponse();
				break;
			}
			case ObjectType::enemy:
			{
				
				if(b.data.enemy.state != EnemyState::dead)
				{
					
					genericResponse();
					
				}
				break;
				
			}
		}
	}
	else if (a.type == ObjectType::bullet )
	{
		bool passthrough = false;
		switch (a.data.bullet.state)
		{
			case BulletState::moving:
			{
				switch (b.type)
				{
					case ObjectType::level:
					{
						//MIX_SetMixerGain(state.mixer, 0.02f);
						MIX_PlayAudio(state.mixer, res.audioShootHit);
						//MIX_SetMixerGain(state.mixer, 1.00f);
						break;
					}
					case ObjectType::enemy:
					{	
						EnemyData& d = b.data.enemy;
						if (d.state != EnemyState::dead)
						{
							b.direction = -a.direction;
							b.shouldFlash = true;
							d.state = EnemyState::damaged;
							if (b.currenAnimation == res.ANIM_ENEMY_IDLE)
							{
								b.texture = res.texEnemyHit;
								b.currenAnimation = res.ANIM_ENEMY_IDLE_HIT;
							}
							else if (b.currenAnimation == res.ANIM_ENEMY_RUN)
							{
								b.texture = res.texEnemyRunHit;
								b.currenAnimation = res.ANIM_ENEMY_RUN_HIT;
							}
							//damge the enemy and flag dead if needed
							d.healthPoints -= 10;
							if (d.healthPoints <= 0)
							{
								d.state = EnemyState::dead;
								b.texture = res.texEnemyDiy;
								b.currenAnimation = res.ANIM_ENEMY_DIY;
							}
							//MIX_SetMixerGain(state.mixer, 0.002);
							MIX_PlayAudio(state.mixer, res.audioShootEnemy);
							//MIX_SetMixerGain(state.mixer, 1.00);
						}
						else
						{
							//don't collide with the enemy, just pass through it
							passthrough = true;
						}
						break;
					}
				}
				if (!passthrough)
				{
					genericResponse();
					a.velocity *= 0;
					a.data.bullet.state = BulletState::coliding;
					a.texture = res.texBulletHit;
					a.currenAnimation = res.ANIM_BULLET_HIT;
					/*a.velocity = glm::vec2(0.0f, 0.0f);
					a.data.bullet.state = BulletState::inactive;  // Mark for reuse
					break;*/
				}
				

			}
		}
	}
	else if (a.type == ObjectType::enemy)
	{

		switch (b.type)
		{
			case ObjectType::level:
			{
				// Enemy (dead or alive) still collides with the ground/walls
				genericResponse();
				break;
			}
			case ObjectType::player:
			{
				// Only push the enemy away from the player if it is NOT dead
				if (a.data.enemy.state != EnemyState::dead)
				{
					genericResponse();
				}
				break;
			}
			case ObjectType::enemy:
			{
				if (a.data.enemy.state != EnemyState::dead && b.data.enemy.state != EnemyState::dead)
				{
					genericResponse();
				}
				break;
			}
		}
	}
}
void checkCollision(const SDLState &state, GameState &gs, const resources &res, GameObject &a, GameObject &b, float deltaTime)
{
	SDL_FRect rectA{
		.x = a.position.x + a.collider.x,
		.y = a.position.y + a.collider.y,
		.w = a.collider.w,
		.h = a.collider.h,
	};
	SDL_FRect rectB{
		.x = b.position.x + b.collider.x,
		.y = b.position.y + b.collider.y,
		.w = b.collider.w,
		.h = b.collider.h,
	};
	SDL_FRect rectC {0};

	if (SDL_GetRectIntersectionFloat(&rectA, &rectB, &rectC))
	{
		// found intersection, response to collision
		collisionResponse(state, gs, res, rectA, rectB, rectC, a, b, deltaTime);
	}
}
void createTiles(const SDLState& state, GameState& gs, const resources& res) {
	

	struct LayerVisitor {
		const SDLState &state;
		GameState &gs;
		const resources &res;

		LayerVisitor(const SDLState& s, GameState& g, const resources& r) : state(s), gs(g), res(r) {}
		
		auto createObject(int i, int j, SDL_Texture* tex, ObjectType type)
		{
			GameObject obj;
			obj.type = type;
			obj.position = glm::vec2(j * TILE_SIZE, state.logH - (res.map->mapHeight - i) * TILE_SIZE);
			obj.texture = tex;
			obj.collider = { 0, 0, TILE_SIZE, TILE_SIZE };
			return obj;
		}

		void operator()(tmx::Layer &layer) {
			std::vector<GameObject> newLayer;
			for (int r = 0; r < res.map->mapHeight; r++) {

				for (int c = 0; c < res.map->mapWidth; c++) {

					const int tGid = layer.data[r * res.map->mapWidth + c];
					if (tGid) {
						const auto itr = std::find_if(res.tileSetTextures.begin(), res.tileSetTextures.end(), [tGid](const TileSetTextures &tst) {
							return tGid >=tst.firstGid && tGid <tst.firstGid +tst.textures.size();
						});
						const TileSetTextures& tst = *itr;
						SDL_Texture* tex = tst.textures[tGid - tst.firstGid];
						
						auto tile = createObject(r, c, tex, ObjectType::level);
						if(layer.name != "Level" && layer.name != "level")
						{
							tile.collider.w = tile.collider.h = 0;
						}
						newLayer.push_back(tile);
					}
				}
			}
			gs.layers.push_back(std::move(newLayer));
		}

		void operator()(tmx::ObjecctGroup &objectGroup) {
			
			std::vector<GameObject> newLayer;
			for(tmx::LayerObject &obj : objectGroup.objects)
			{
				// Process each object in the group
				glm::vec2 objPos(obj.x - res.map->tileWidth / 2, (obj.y - res.map->tileHeight / 2) + (state.logH - res.map->mapHeight * TILE_SIZE));
				if(obj.type == "player" || obj.type == "Player")
				{
					// Create player object
					GameObject player = createObject(1, 1, res.texIdle, ObjectType::player);
					player.data.player = playerData();
					player.animations = res.PlyerAnims;
					player.currenAnimation = res.ANIM_PLAYER_IDLE;
					//player.velocity = glm::vec2(0.0f, 0.0f);
					player.position = objPos;
					player.acceleration = glm::vec2(300.0, 0);
					player.maxSpeedX = 100;
					player.dynamic = true;
					player.collider = SDL_FRect{ .x = 1, .y = 1, .w = 28, .h = 30 };
					newLayer.push_back(player);
					gs.playerIndex = newLayer.size() - 1; // Store the index of the player object
					gs.playerLayer = gs.layers.size(); // Store the index of the layer containing the player object.
				}
				else if (obj.type == "enemy" || obj.type == "Enemy") {
					// Initialize enemy tile properties
					GameObject o = createObject(1, 1, res.texEnemy, ObjectType::enemy);
					o.data.enemy = EnemyData();
					o.currenAnimation = res.ANIM_ENEMY_IDLE;
					o.animations = res.enemyAnims;
					o.position = objPos;
					o.data.enemy.spawnPosition = objPos;
					o.collider = { 7, 3, 20, 28 };
					o.maxSpeedX = 100.0f;
					o.dynamic = true;
					newLayer.push_back(o);
//
				}
				
			}
			gs.layers.push_back(std::move(newLayer));
		}
	};

	LayerVisitor visitor(state, gs, res);
	for(auto &Layer : res.map->layers)
	{
		std::visit(visitor, Layer);
	}
}

//void createTiles(const SDLState& state, GameState& gs, const resources& res)
//{
//	/*
//		 1 - Ground
//		 2 - Panel
//		 3 - Enemy
//		 4 - Player
//		 5 - Grass
//		 6 - Brick
//	 */
//	
//	short map[MAP_ROWS][MAP_COLS] ={
//		0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
//		0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
//		0,0,0,2,0,0,0,0,0,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,3,0,2,0,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
//		4,0,2,2,2,0,0,0,3,2,2,2,0,3,0,0,0,0,0,3,0,0,0,2,2,2,2,0,0,0,0,3,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
//		1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
//	};
//
//	short foreground[MAP_ROWS][MAP_COLS] = {
//		0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
//		0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
//		0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
//		5,5,0,0,0,0,0,0,0,0,0,0,5,5,5,0,0,5,5,5,5,5,5,0,0,0,0,0,0,5,5,5,5,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
//		0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
//	};
//
//	short background[MAP_ROWS][MAP_COLS] = {
//		0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
//		0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,6,6,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
//		0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,6,6,6,6,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
//		0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,6,6,6,6,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
//		0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
//	};
//
//	const auto loadMap = [&state, &gs, &res](short layer[MAP_ROWS][MAP_COLS]) 
//	{
//			const auto createObject = [&state](int i, int j, SDL_Texture* tex, ObjectType type)
//				{
//					GameObject obj;
//					obj.type = type;
//					obj.position = glm::vec2(j * TILE_SIZE, state.logH - (MAP_ROWS - i) * TILE_SIZE);
//					obj.texture = tex;
//					obj.collider = { 0, 0, TILE_SIZE, TILE_SIZE };
//					return obj;
//				};
//
//			for (int i = 0; i < MAP_ROWS; ++i)
//			{
//				for (int j = 0; j < MAP_COLS; ++j)
//				{
//					switch (layer [i][j])
//					{
//					case 1: // Ground
//					{
//						GameObject o = createObject(i, j, res.texGround, ObjectType::level);
//						gs.layers[LAYER_IDX_LEVEL].push_back(o);
//						break;
//					}
//
//					case 2: // Panel
//					{
//						GameObject o = createObject(i, j, res.texPanel, ObjectType::level);
//						gs.layers[LAYER_IDX_LEVEL].push_back(o);
//						break;
//					}
//					case 3:
//					{
//						// Enemy		
//						// Initialize enemy tile properties
//						GameObject o = createObject(i, j, res.texEnemy, ObjectType::enemy);
//						o.data.enemy = EnemyData();
//						o.currenAnimation = res.ANIM_ENEMY_IDLE;
//						o.animations = res.enemyAnims;
//						o.collider = { 7, 3, 20, 28 };
//						o.maxSpeedX = 100.0f;
//						o.dynamic = true;
//						gs.layers[LAYER_IND_CHARACTERS].push_back(o);
//
//						break;
//					} 
//					case 4:
//					{ // Player
//						//Create Our player object
//						GameObject player = createObject(i, j, res.texIdle, ObjectType::player);
//						player.data.player = playerData();
//						player.animations = res.PlyerAnims;
//						player.currenAnimation = res.ANIM_PLAYER_IDLE;
//						//player.velocity = glm::vec2(0.0f, 0.0f);
//						//player.position = glm::vec2(0.0f, 0.0f);
//						player.acceleration = glm::vec2(300.0, 0);
//						player.maxSpeedX = 100;
//						player.dynamic = true;
//						player.collider = SDL_FRect{ .x = 1, .y = 1, .w = 28, .h = 30 };
//						gs.layers[LAYER_IND_CHARACTERS].push_back(player);
//						gs.playerIndex = gs.layers[LAYER_IND_CHARACTERS].size() - 1;
//						break;
//					}
//					case 5: // Grass
//					{
//						GameObject o = createObject(i, j, res.texGrass, ObjectType::level);
//						gs.foregroundTiles.push_back(o);
//						break;
//					}
//					case 6: // Brick
//					{
//						GameObject o = createObject(i, j, res.texBrick, ObjectType::level);
//						gs.backgroundTiles.push_back(o);
//						break;
//					}
//					}
//				}
//			}
//		
//	};
//	loadMap(map);
//	loadMap(foreground);
//	loadMap(background);
//	assert(gs.playerIndex != -1);//assert is a macro that checks if the condition is true. If it is false, the program will terminate and print an error message. In this case, it checks if the playerIndex is not -1, which means that a player object was created successfully.
//}

void handleKeyInput(const SDLState &state, GameState &gs, GameObject &obj, SDL_Scancode key, bool KeyDown)
{
	const float JUMP_FORCE = -200.0f;
	if (obj.type == ObjectType::player)
	{
		switch (obj.data.player.state)
		{
			case PlayerState::IDLE: {
				if (key == SDL_SCANCODE_SPACE && KeyDown)
				{
					obj.data.player.state = PlayerState::JUMPING;
					obj.velocity.y = JUMP_FORCE;
				}
				break;
			}
			case PlayerState::running:
			{
				if (key == SDL_SCANCODE_SPACE && KeyDown)
				{
					obj.data.player.state = PlayerState::JUMPING;
					obj.velocity.y = JUMP_FORCE;
				}
				break;
			}
		}
		
	}
}
void drawParalaxBackground(SDL_Renderer *renderer, SDL_Texture *tex, float xVelocity, float &scrollPso, float scrollFactor, float daltaTime)
{
	scrollPso -= xVelocity * scrollFactor * daltaTime;
	if (scrollPso <= -tex->w)
	{
		scrollPso = 0;
	}
	SDL_FRect dst{
		.x = scrollPso,.y = 0,
		.w = tex->w * 2.0f,
		.h = static_cast<float>(tex->h),
	};

	SDL_RenderTextureTiled(renderer, tex, nullptr, 1, &dst);
}


void cleanup(SDLState& state)
{
	SDL_DestroyWindow(state.win);// SDL_DestroyWindow destroys the window and frees the memory associated with it.
	SDL_DestroyRenderer(state.rend);// SDL_DestroyRenderer destroys the renderer and frees the memory associated with it.
	MIX_DestroyMixer(state.mixer);
	state.mixer = nullptr;
	state.track = nullptr;
	SDL_Quit();// SDL_Quit cleans up all initialized subsystems and frees any resources that were allocated by SDL.

}