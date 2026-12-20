#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <cmath>
#include<string>
#include<vector>


//-------------------- Pantalla (vertical, como la recreativa ----------------------------
constexpr int ANCHO = 224;
constexpr int ALTO = 256;
constexpr int ESCALA = 3;


// ------------------ Jugador --------------------------
constexpr float TAM_NAVE = 20.0f;
constexpr float VELOCIDAD_JUGADOR = 110.0f;
constexpr float Y_JUGADOR = ALTO - 20.0f;
constexpr int MAX_BALAS_JUGADOR = 2;                    // en Galaga solo hay dos disparos a la vez
constexpr float VELOCIDAD_BALA = 240.0f;
constexpr float TIEMPO_INVENCIBLE = 2.0f;
constexpr float VIDAS_INICIALES = 3;


//-------------------- Enemigos -----------------------------
constexpr int   COLUMNAS = 8;
constexpr int   FILAS = 3;
constexpr float TAM_ENEMIGO = 20.0f;
constexpr float SEPARACION_X = 20.0f;
constexpr float SEPARACION_Y = 18.0f;
constexpr float Y_FORMACION = 40.0f;
constexpr float AMPLITUD_VAIVEN = 16.0f;				// cuánto se balancea la formación
constexpr float VELOCIDAD_PICADO = 70.0f;
constexpr float VELOCIDAD_REGRESO = 90.0f;
constexpr float INTERVALO_PICADO = 2.0f;				// segundos entre picados (ola 1)
constexpr float VELOCIDAD_BALA_ENEMIGA = 110.0f;



//-------------------- Efectos ---------------------------------------------
constexpr float	DURACION_EXPLOSION = 0.5f;
constexpr int	NUM_ESTRELLAS = 60;


// Si tus PNG miran hacia el lado contrario, pon esto a true
constexpr bool	VOLTEAR_NAVE = false;
constexpr bool VOLTEAR_ENEMIGOS = false;


struct Sprite {
	SDL_Texture* tex = nullptr;			// no se encontro el PNG
	float w = 0, h = 0;						// tamaño original de la imagen
};

struct Bala { float x, y, vy; };
struct Explosion { float x, y, t; };
struct Estrella { float x, y, vel; Uint8 brillo; };


Sprite cargarSprite(SDL_Renderer* render, const char* nombre) {
	Sprite s;
	std::string ruta = std::string(SDL_GetBasePath()) + "assets_galaga\\" + nombre;

	SDL_Surface* sup = SDL_LoadPNG(ruta.c_str());				// PNG -> memoria ram
	if (!sup) {
		SDL_Log("No se pudo cargar %s: %s ", ruta.c_str(), SDL_GetError());
		return s;
	}

	s.tex = SDL_CreateTextureFromSurface(render, sup);			// RAM -> tarjeta grafica
	SDL_DestroySurface(sup);
	if (s.tex) {
		SDL_SetTextureScaleMode(s.tex, SDL_SCALEMODE_NEAREST);		// pixeles nitidos
		SDL_GetTextureSize(s.tex, &s.w, &s.h);
	}

	return s;
}


// Dibuja un sprite centrado en (cx, cy) que cabe en un cuadrado de lado 'tam'.
// Si no hay imagen, dibuja un rectángulo del color indicado.
void dibujarSprite(SDL_Renderer* render, const Sprite& s, float cx, float cy, float tam, bool voltear, Uint8 r, Uint8 g, Uint8 b) {
	if (!s.tex) {
		SDL_FRect rect{ cx - tam / 2, cy - tam / 2, tam, tam };
		SDL_SetRenderDrawColor(render, r, g, b, 255);
		SDL_RenderFillRect(render, &rect);
		return;
	}

	// Mantener la proporcion de la imagen
	float escala = tam / SDL_max(s.w, s.h);
	float w = s.w * escala, h = s.h * escala;
	SDL_FRect dest{ cx - w / 2,cy - h / 2,w,h };
	SDL_RenderTextureRotated(render, s.tex, nullptr, &dest, 0.0, nullptr, voltear ? SDL_FLIP_VERTICAL : SDL_FLIP_NONE);

}


//	Los PNG del pack son grandes(más de 16 píxeles). `dibujarSprite` los** reduce** para que quepan en 16×16 sin deformarlos.
//	Por eso trabajamos con el * *centro * *del objeto(`cx, cy`) en vez de la esquina : es más cómodo con sprites.


int main(int argc, char* argv[]) {

	if (!SDL_Init(SDL_INIT_VIDEO)) {
		SDL_Log("Error al iniciar SDL: %s", SDL_GetError());
		return 1;
	}

	SDL_Window* ventana = nullptr;
	SDL_Renderer* render = nullptr;
	if (!SDL_CreateWindowAndRenderer("Galaga SDL3", ANCHO * ESCALA, ALTO * ESCALA, 0, &ventana, &render)) {
		SDL_Log("Error al crear la ventana: %s", SDL_GetError());
		SDL_Quit();
		return 1;
	}

	// Dibujamos en 224x256 y SDL lo amplía a la ventana (píxeles grandes y nítidos)
	SDL_SetRenderLogicalPresentation(render, ANCHO, ALTO, SDL_LOGICAL_PRESENTATION_INTEGER_SCALE);
	SDL_SetRenderVSync(render, 1);
	SDL_srand(0);			//semilla aleatoria basada en la hora

	// ---- cargar los sprites ---------
	Sprite sprNave		= cargarSprite(render, "nave.png");
	Sprite sprEnemigo1 = cargarSprite(render, "enemigo1.png");
	Sprite sprEnemigo2 = cargarSprite(render, "enemigo2.png");
	Sprite sprExplosion = cargarSprite(render, "explosion.png");

	std::vector<Estrella> estrellas;
	for (int i = 0; i < NUM_ESTRELLAS; i++) {
		estrellas.push_back({ SDL_randf() * ANCHO, SDL_randf() * ALTO, 
			20.0f + SDL_randf() * 60.0f, (Uint8)(80 + SDL_rand(176)) });
	}
	

	// ----- Estado de la partida -----
	float jugadorX = ANCHO / 2.0f;






	// (Paso 2: aqui cargamos los graficos)

	// ------------ Bucle del juego -------------------------------

	Uint64 ultimo = SDL_GetTicksNS();
	bool jugando = true;
	while (jugando) {
		// 1. Tiempo transcurrido desde el fotograma anterior, en segundos
		Uint64 ahora = SDL_GetTicksNS();
		float dt = (ahora - ultimo) / 1'000'000'000.0f;
		ultimo = ahora;
		if (dt > 0.05f) {
			dt = 0.05f;		// evita saltos enormes si la ventana se congela
		}

		// 2 Eventos
		SDL_Event e;
		while (SDL_PollEvent(&e)) {
			if (e.type == SDL_EVENT_QUIT) jugando = false;		// boton x de la ventana	
			if (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_ESCAPE) jugando = false;
		}

		// 3. Actualizar (lógica del juego usando dt)
		// (aquí irá el movimiento, los disparos, las colisiones...)

		// 4. Dibujar
		SDL_SetRenderDrawColor(render, 0, 0, 0, 255);			// negro
		SDL_RenderClear(render);								// borrar la pantalla
		// ( aqui dibujamos estrellas, enemigos, nave, balas y marcador)
		dibujarSprite(render, sprNave, jugadorX, Y_JUGADOR, TAM_NAVE, VOLTEAR_NAVE, 60, 200, 255);
		
		SDL_RenderPresent(render);
	}

	
	SDL_DestroyTexture(sprNave.tex);
	SDL_DestroyRenderer(render);
	SDL_DestroyWindow(ventana);
	SDL_Quit();
	return 0;
}