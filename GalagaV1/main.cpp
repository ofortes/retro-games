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
constexpr int   VIDAS_INICIALES = 3;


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

enum class Estado { Formacion, Picado, Volviendo, Muerto };

struct Enemigo {
	int fila = 0, col = 0;
	float x = 0, y = 0;				// centro del enemigo
	Estado estado = Estado::Formacion;
	float t = 0;					// tiempo que lleva en picado
	float cadencia = 0;				// tiempo hasta su proximo disparo

};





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

void dibujarExplosion(SDL_Renderer* render, const Sprite& s, const Explosion& ex) {
	float progreso = ex.t / DURACION_EXPLOSION;					// de 0 a 1
	if (!s.tex) {
		float tam = 4 + progreso * 16;
		SDL_FRect rect{ ex.x - tam / 2, ex.y - tam / 2, tam, tam };
		SDL_SetRenderDrawColor(render, 255, 140, 0, 255);
		SDL_RenderFillRect(render, &rect);
		return;
	}

	int fotogramas = SDL_max(1, (int)(s.w / s.h));			// p, ej 384x64 -> 6
	int actual = SDL_min((int)(progreso * fotogramas), fotogramas - 1);
	SDL_FRect src{ actual * s.h, 0, s.h, s.h };
	SDL_FRect dst{ ex.x - 12, ex.y - 12,24,24 };
	SDL_RenderTexture(render, s.tex, &src, &dst);
}

SDL_FRect rectDe(float cx, float cy, float tam) {
	return SDL_FRect{ cx - tam / 2, cy - tam / 2, tam,tam };
}

void posicionHueco(int fila, int col, float vaiven, float& x, float& y) {
	float anchoFormacion = (COLUMNAS - 1) * SEPARACION_X;
	x = (ANCHO - anchoFormacion) / 2 + col * SEPARACION_X + vaiven;
	y = Y_FORMACION + fila * SEPARACION_Y;
}


void crearFormacion(std::vector<Enemigo>& enemigos) {
	enemigos.clear();
	for (int f = 0; f < FILAS; f++) {
		for (int c = 0; c < COLUMNAS; c++) {
			Enemigo e;
			e.fila = f;
			e.col = c;
			posicionHueco(f, c, 0, e.x, e.y);
			enemigos.push_back(e);
		}
	}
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
	int vidas = VIDAS_INICIALES;
	int puntos = 0;
	int ola = 1;
	float invencible = 0;					// >0 = parpadea y no le dan
	bool gameOver = false;
	float tiempo = 0;						// reloj general (para el vaiven)
	float temporizadorPicado = INTERVALO_PICADO;
	float mensajeOla = 2.0f;				// tiempo que se muestra "OLA n"


	std::vector<Bala>		balasJugador;
	std::vector<Bala>		balasEnemigas;
	std::vector<Explosion>	explosiones;

	std::vector<Enemigo> enemigos;
	crearFormacion(enemigos);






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
			if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat) {
				if (e.key.key == SDLK_ESCAPE) jugando = false;

				// Disparar (maximo 2 balas en pantalla)
				if (e.key.key == SDLK_SPACE && !gameOver &&
					(int)balasJugador.size() < MAX_BALAS_JUGADOR) {
					balasJugador.push_back({ jugadorX, Y_JUGADOR - 8, -VELOCIDAD_BALA });
				}
			}
		}

		// 3. Actualizar (lógica del juego usando dt)

		tiempo += dt;

		// Estrellas bajan siempre, aunque sea game over
		for (Estrella& s : estrellas) {
			s.y += s.vel * dt;
			if (s.y > ALTO) {
				s.y = 0; s.x = SDL_randf() * ANCHO;
			}
		}

		// Explosiones: avanzan y se borran al terminar (tambien en game over)
		for (Explosion& ex : explosiones) ex.t += dt;
		std::erase_if(explosiones, [](const Explosion& ex) { return ex.t >= DURACION_EXPLOSION; });

		if (!gameOver) {
			// --- Mover al jugador --
			const bool* teclas = SDL_GetKeyboardState(nullptr);
			if (teclas[SDL_SCANCODE_LEFT]) jugadorX -= VELOCIDAD_JUGADOR * dt;
			if (teclas[SDL_SCANCODE_RIGHT]) jugadorX += VELOCIDAD_JUGADOR * dt;
			jugadorX = SDL_clamp(jugadorX, TAM_NAVE / 2, ANCHO - TAM_NAVE / 2);

			// -- Mover balas --
			for (Bala& b : balasJugador) b.y += b.vy * dt;
			for (Bala& b : balasEnemigas) b.y += b.vy * dt;

			//std::erase_if (c++20) borra del vector las balas que han salido del  pantalla
			std::erase_if(balasJugador, [](const Bala& b) { return b.y < -8; });
			std::erase_if(balasEnemigas, [](const Bala& b) { return b.y > ALTO + 8; });

			// (Paso 6: aqui ira el temporizador de picado)
			temporizadorPicado -= dt;
			if (temporizadorPicado <= 0) {
				std::vector<int> candidatos;
				for (int i = 0; i < (int)enemigos.size(); i++) {
					if (enemigos[i].estado == Estado::Formacion) candidatos.push_back(i);
				}
				if (!candidatos.empty()) {
					Enemigo& elegido = enemigos[candidatos[SDL_rand((int)candidatos.size())]];
					elegido.estado = Estado::Picado;
					elegido.t = 0;
					elegido.cadencia = 0.5f + SDL_randf();
				}
				temporizadorPicado = INTERVALO_PICADO / (1.0f + (ola - 1) * 0.3f);
			}

			// --- Mover enemigos segun su estado ---
			float vaiven = std::sin(tiempo * 1.2f) * AMPLITUD_VAIVEN;
			for (Enemigo& en : enemigos) {
				float huecoX, huecoY;
				posicionHueco(en.fila, en.col, vaiven, huecoX, huecoY);

				switch (en.estado) {
				case Estado::Formacion:
					en.x = huecoX;
					en.y = huecoY;
					break;
					// (los demas estados en el paso 6)
				case Estado::Picado: {
					en.t += dt;
					en.y += (VELOCIDAD_PICADO + ola * 5) * dt;
					// Se acerca al jugador y ademas haces eses
					float direccion = (jugadorX > en.x) ? 1.0f : -1.0f;
					en.x += direccion * 35.0f * dt + std::cos(en.t * 4.0f) * 70.0f * dt;

					// Dispara de vez en cuando, solo si aun esta por encima del juegador
					en.cadencia -= dt;
					if (en.cadencia <= 0 && en.y < Y_JUGADOR - 50) {
						balasEnemigas.push_back({ en.x, en.y + 8, VELOCIDAD_BALA_ENEMIGA });
						en.cadencia = 0.8f + SDL_randf();
					}

					// Si sale por debajo, reaparece arriba y vuelve a su hueco
					if (en.y > ALTO + TAM_ENEMIGO) {
						en.y = -TAM_ENEMIGO;
						en.estado = Estado::Volviendo;
					}
					break;
				}

				case Estado::Volviendo: {
					float dx = huecoX - en.x, dy = huecoY - en.y;
					float distancia = std::sqrt(dx * dx + dy * dy);
					float paso = VELOCIDAD_REGRESO * dt;
					if (distancia <= paso) {
						en.estado = Estado::Formacion;		// ya ha llegado
					}
					else {
						en.x += dx / distancia * paso;
						en.y += dy / distancia * paso;
					}
					break;
				}

				case Estado::Muerto:
					break;
				}
			}

			// --- Colision: balas del jugador contra enemigos ---
			for (Bala& b : balasJugador) {
				SDL_FRect rBala{ b.x - 1, b.y - 3,2,6 };
				for (Enemigo& en: enemigos) {
					if (en.estado == Estado::Muerto) continue;
					SDL_FRect rEnemigo = rectDe(en.x, en.y, TAM_ENEMIGO - 2);
					if (SDL_HasRectIntersectionFloat(&rBala, &rEnemigo)) {
						//En picado vale el dob le, como en la recreativa
						int valor = (en.fila == 0) ? 150 : 50;
						if (en.estado != Estado::Formacion) valor *= 2;
						puntos += valor;
						en.estado = Estado::Muerto;
						explosiones.push_back({ en.x, en.y,0 });
						b.y = -100;										// la bala se borra en el proximo fotograma
						break;
					}
				}
			}
		}

		// 4. Dibujar (orden: estrellas, enemigos, nave, balas, explosiones, marcador)
		SDL_SetRenderDrawColor(render, 0, 0, 0, 255);			// negro
		SDL_RenderClear(render);								// borrar la pantalla

		for (const Estrella& s : estrellas) {
			SDL_SetRenderDrawColor(render, s.brillo, s.brillo, s.brillo, 255);
			SDL_RenderPoint(render, s.x, s.y);
		}

		for (const Enemigo& en : enemigos) {
			if (en.estado == Estado::Muerto) continue;
			if (en.fila == 0) {
				dibujarSprite(render, sprEnemigo1, en.x, en.y, TAM_ENEMIGO, VOLTEAR_ENEMIGOS, 220, 40, 40);
			}
			else {
				dibujarSprite(render, sprEnemigo2, en.x, en.y, TAM_ENEMIGO, VOLTEAR_ENEMIGOS, 220, 220, 40);
			}
		}

		// ---  Aqui la nave
		dibujarSprite(render, sprNave, jugadorX, Y_JUGADOR, TAM_NAVE, VOLTEAR_NAVE, 60, 200, 255);

		SDL_SetRenderDrawColor(render, 255, 255, 255, 255);
		for (const Bala& b: balasJugador)
		{
			SDL_FRect r{ b.x - 1, b.y - 3,2,6 };
			SDL_RenderFillRect(render, &r);
		}

		SDL_SetRenderDrawColor(render, 255, 80, 80, 255);
		for (const Bala& b : balasEnemigas) {
			SDL_FRect r{ b.x - 1 , b.y - 3,2,6 };
			SDL_RenderFillRect(render, &r);
		}

		for (const Explosion& ex : explosiones) dibujarExplosion(render, sprExplosion, ex);

		// Marcador (fuente de 8x8 pixeles), encima de todo
		SDL_SetRenderDrawColor(render, 255, 255, 255, 255);
		SDL_RenderDebugTextFormat(render, 4, 4, "PUNTOS %d", puntos);
		SDL_RenderDebugTextFormat(render, ANCHO - 60, 4, "VIDAS %d", vidas);

		SDL_RenderPresent(render);
	}

	// Liberar texturas (SDL_DestroyTexture acepta nullptr sin problema)
	SDL_DestroyTexture(sprNave.tex);
	SDL_DestroyTexture(sprEnemigo1.tex);
	SDL_DestroyTexture(sprEnemigo2.tex);
	SDL_DestroyTexture(sprExplosion.tex);
	SDL_DestroyRenderer(render);
	SDL_DestroyWindow(ventana);
	SDL_Quit();
	return 0;
}