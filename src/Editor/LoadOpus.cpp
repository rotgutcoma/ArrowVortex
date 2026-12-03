#include <Core/StringUtils.h>

#include <Editor/Sound.h>

#include <opusfile.h>
#include <errno.h>

#include <cstring>
#include <fstream>

#include <System/File.h>

namespace Vortex {
namespace {

struct OpusLoader : public SoundSource {
    ~OpusLoader() override;

    int getFrequency() override { return frequency; }
    int getNumFrames() override { return numFrames; }
    int getNumChannels() override { return numChannels; }
    int getBytesPerSample() override { return 2; }

    int readFrames(int frames, short* buffer) override;

    OggOpusFile* opusfile = nullptr;
    int numFrames;
    int numFramesLeft;
    int numChannels;
    int frequency;
    int bitstream;
    std::ifstream file;
};

OpusLoader::~OpusLoader() {
    if (opusfile != nullptr) {
        op_free(opusfile);
    }
}

int OpusLoader::readFrames(int frames, short* buffer) {
    int bytesRead = op_read(opusfile, buffer, frames * numChannels, &bitstream);
    if (bytesRead < 0) bytesRead = 0;
    return bytesRead;
}

static int OvRead(void* loader, unsigned char* ptr, int nbytes) {
    std::ifstream& file = static_cast<OpusLoader*>(loader)->file;
    file.read(reinterpret_cast<char*>(ptr), nbytes);
    return file.gcount();
}

static int OvSeek(void* loader, opus_int64 offset, int whence) {
    std::ifstream& file = static_cast<OpusLoader*>(loader)->file;
    file.seekg(offset, static_cast<std::ios::seekdir>(whence));
    return file.fail();
}

static opus_int64 OvTell(void* loader) {
    std::ifstream& file = static_cast<OpusLoader*>(loader)->file;
    return file.tellg();
}

static void ReadComment(const char* str, int len, const char* tag,
                        std::string& out) {
    const char* end = str + len;
    int taglen = static_cast<int>(strlen(tag));
    if (taglen < len && memcmp(str, tag, taglen) == 0) {
        str += taglen;
        while (str != end && (*str == ' ' || *str == '\t')) ++str;
        if (str != end && *str == '=') ++str;
        while (str != end && (*str == ' ' || *str == '\t')) ++str;
        out = std::string(str, static_cast<size_t>(end - str));
    }
}

};  // anonymous namespace.

SoundSource* LoadOpus(std::ifstream&& file, std::string& title,
                      std::string& artist) {
    OpusLoader* loader = new OpusLoader;
    loader->file = std::move(file);

    // Try to open the ogg-opus file.
    OpusFileCallbacks cb = {OvRead, OvSeek, OvTell, nullptr};
    int res;
    OggOpusFile* opusfile = op_open_callbacks(loader, &cb, nullptr, 0, &res);
    if (res < 0) {
        op_free(opusfile);
        delete loader;
        return nullptr;
    }

    // Read the metadata.
    const OpusTags* comments = op_tags(opusfile, -1);
    if (comments) {
        for (int i = 0; i < comments->comments; ++i) {
            const char* str = comments->user_comments[i];
            int len = comments->comment_lengths[i];
            ReadComment(str, len, "ARTIST", artist);
            ReadComment(str, len, "TITLE", title);
        }
    }

    // The file is valid, return the ogg-opus loader.

    loader->opusfile = opusfile;
    loader->bitstream = 0;
    loader->frequency = 48000;
    loader->numChannels = op_channel_count(opusfile, -1);
    loader->numFrames = op_pcm_total(opusfile, -1);
    loader->numFramesLeft = loader->numFrames;

    return loader;
}

};  // namespace Vortex
