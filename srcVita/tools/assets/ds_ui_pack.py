import ds_effect_movies
import ds_effects
import ds_sprites
import ds_textures


class UiPack:
    """Reads an interface part from a texture, a sprite resource or one frame of an effect movie."""

    def __init__(self, textures, sprites, arm9):
        self.textures = textures
        self.sprites = sprites
        self.arm9 = arm9
        self.movies = {}

    def sprite_parts(self, resource, language):
        try:
            return ds_sprites.resource_parts(self.sprites, ds_sprites.resolve(self.arm9, resource, language), language)
        except ds_sprites.SpriteRefused as error:
            raise ds_textures.TextureRefused("sprite %#x: %s" % (resource, error))

    def movie_bytes(self, effect, language):
        try:
            return ds_effects.EffectPack(self.textures.pack).effect_bytes(effect, language)
        except ds_effects.EffectRefused as error:
            raise ds_textures.TextureRefused("effect %d: %s" % (effect, error))

    def movie_frames(self, effect, language):
        if (effect, language) not in self.movies:
            try:
                movie, textures, playback = ds_effect_movies.open_movie(self.movie_bytes(effect, language), language)
                self.movies[(effect, language)] = ds_effect_movies.frames_of(movie, textures, playback["vertices"], playback["frame_count"])
            except (ds_effect_movies.EffectMovieRefused, ds_effects.EffectRefused) as error:
                raise ds_textures.TextureRefused("effect %d: %s" % (effect, error))
        return self.movies[(effect, language)]

    def texture_bytes(self, index, language=1):
        if isinstance(index, dict) and "sprite" in index:
            return b"".join(self.sprite_parts(index["sprite"], language))
        if isinstance(index, dict) and "movie" in index:
            return self.movie_bytes(index["movie"], language)
        return self.textures.texture_bytes(index, language)

    def texture(self, index, language=1, first_color_is_clear=True):
        if isinstance(index, dict) and "sprite" in index:
            frames = ds_sprites.frames_of_parts(*self.sprite_parts(index["sprite"], language))
            frame = index.get("frame", 0)
            if frame >= len(frames):
                raise ds_textures.TextureRefused("sprite %#x has no frame %d" % (index["sprite"], frame))
            width, height, rgba = frames[frame][:3]
            return width, height, bytes(rgba)
        if isinstance(index, dict) and "movie" in index:
            cells, frames = self.movie_frames(index["movie"], language)
            if index["frame"] >= len(frames) or frames[index["frame"]] is None:
                raise ds_textures.TextureRefused("effect %d draws nothing at frame %d" % (index["movie"], index["frame"]))
            image = cells[frames[index["frame"]]["cell"]]
            return image.shape[1], image.shape[0], image.tobytes()
        return self.textures.texture(index, language, first_color_is_clear)
