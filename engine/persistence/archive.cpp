#include "engine/persistence/archive.hpp"

#include <zstd.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <fstream>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

namespace xy::persistence {
namespace {

constexpr std::size_t frame_limit = 2 * 1024 * 1024;
constexpr std::uint64_t checksum_initial = 14695981039346656037ULL;
constexpr std::array signature{std::byte{'X'}, std::byte{'Y'}, std::byte{'W'}, std::byte{'O'},
    std::byte{'R'}, std::byte{'L'}, std::byte{'D'}, std::byte{0x1a}};
using Timer = std::chrono::steady_clock;

double milliseconds(Timer::time_point start) {
    return std::chrono::duration<double, std::milli>(Timer::now() - start).count();
}

std::uint64_t hash(std::span<const std::byte> data, std::uint64_t value = checksum_initial) {
    for (auto byte : data) value = (value ^ std::to_integer<unsigned char>(byte)) * 1099511628211ULL;
    return value;
}

template<class T> auto pack(T data) {
    std::array<std::byte, sizeof(T)> result{};
    for (std::size_t i = 0; i < sizeof(T); ++i) result[i] = static_cast<std::byte>((data >> (8 * i)) & 255);
    return result;
}

struct Frame {
    std::uint16_t type{}, version{};
    std::uint32_t index{}, raw{}, packed{};
    std::uint8_t method{};
    std::uint64_t digest{};
};

void check_zstd(std::size_t result) {
    if (ZSTD_isError(result)) throw PersistenceError(std::string("Zstandard: ") + ZSTD_getErrorName(result));
}

}

struct ArchiveWriter::Impl {
    std::ofstream file;
    ArchiveInfo info;
    std::vector<std::byte> raw, compressed;
    std::unique_ptr<ZSTD_CCtx, decltype(&ZSTD_freeCCtx)> context{ZSTD_createCCtx(), ZSTD_freeCCtx};
    std::uint16_t type{}, version{};
    std::uint32_t index{};
    int compression;

    Impl(const std::filesystem::path& path, int level)
        : file(path, std::ios::binary | std::ios::trunc), compression(level) {
        if (!file || !context || level < 1 || level > 12) throw PersistenceError("Falha ao abrir o arquivo temporário.");
        info.checksum = checksum_initial;
        raw.reserve(frame_limit);
        compressed.resize(ZSTD_compressBound(frame_limit));
        emit(signature);
        emit(pack(format_version));
        emit(pack(std::uint32_t{0x01020304}));
    }

    void emit(std::span<const std::byte> data) {
        if (info.file_bytes + data.size() > archive_limit) throw PersistenceError("Limite do arquivo excedido.");
        const auto start = Timer::now();
        file.write(reinterpret_cast<const char*>(data.data()), data.size());
        if (!file) throw PersistenceError("Falha de escrita, confira o espaço disponível.");
        info.io_ms += milliseconds(start);
        info.checksum = hash(data, info.checksum);
        info.file_bytes += data.size();
    }

    void header(const Frame& f) {
        std::array<std::byte, 25> buffer{};
        auto out = buffer.begin();
        const auto append = [&](auto value) {
            const auto field = pack(value);
            out = std::copy(field.begin(), field.end(), out);
        };
        append(f.type); append(f.version); append(f.index); append(f.raw);
        append(f.packed); append(f.method); append(f.digest);
        emit(buffer);
    }

    void flush() {
        if (raw.empty()) return;
        if (info.raw_bytes + raw.size() > archive_limit) throw PersistenceError("Limite de dados descomprimidos excedido.");
        const auto start = Timer::now();
        const auto size = ZSTD_compressCCtx(context.get(), compressed.data(), compressed.size(),
                                           raw.data(), raw.size(), compression);
        check_zstd(size);
        info.codec_ms += milliseconds(start);
        const bool use_compression = size < raw.size();
        const std::span<const std::byte> output = use_compression
            ? std::span<const std::byte>(compressed).first(size) : std::span<const std::byte>(raw);
        header({type, version, index++, static_cast<std::uint32_t>(raw.size()),
            static_cast<std::uint32_t>(output.size()), static_cast<std::uint8_t>(use_compression), hash(raw)});
        emit(output);
        info.raw_bytes += raw.size();
        raw.clear();
    }
};

ArchiveWriter::ArchiveWriter(const std::filesystem::path& path, int level)
    : impl_(std::make_unique<Impl>(path, level)) {}
ArchiveWriter::~ArchiveWriter() = default;

void ArchiveWriter::begin(std::uint16_t type, std::uint16_t version) {
    if (type == 0 || version == 0 || impl_->type != 0) throw PersistenceError("Ordem de blocos inválida.");
    impl_->type = type;
    impl_->version = version;
    impl_->index = 0;
}

void ArchiveWriter::bytes(std::span<const std::byte> value) {
    if (!impl_->type) throw PersistenceError("Bloco ausente.");
    while (!value.empty()) {
        const auto count = std::min(value.size(), frame_limit - impl_->raw.size());
        impl_->raw.insert(impl_->raw.end(), value.begin(), value.begin() + count);
        value = value.subspan(count);
        if (impl_->raw.size() == frame_limit) impl_->flush();
    }
}

void ArchiveWriter::end() {
    if (!impl_->type) throw PersistenceError("Bloco ausente.");
    impl_->flush();
    impl_->header({impl_->type, impl_->version, impl_->index, 0, 0, 0, 0});
    impl_->type = 0;
}

ArchiveInfo ArchiveWriter::finish() {
    if (impl_->type != 0) throw PersistenceError("Bloco incompleto.");
    impl_->header({});
    const auto start = Timer::now();
    impl_->file.close();
    if (impl_->file.fail()) throw PersistenceError("Falha ao finalizar a escrita.");
    impl_->info.io_ms += milliseconds(start);
    return impl_->info;
}

struct ArchiveReader::Impl {
    std::ifstream file;
    ArchiveInfo info;
    std::vector<std::byte> raw, compressed;
    std::unique_ptr<ZSTD_DCtx, decltype(&ZSTD_freeDCtx)> context{ZSTD_createDCtx(), ZSTD_freeDCtx};
    std::uint16_t type{}, version{};
    std::uint32_t index{};
    std::size_t cursor{};

    explicit Impl(const std::filesystem::path& path) : file(path, std::ios::binary) {
        std::error_code problem;
        const auto size = std::filesystem::file_size(path, problem);
        if (!file || !context || problem || size > archive_limit) throw PersistenceError("Arquivo ausente ou tamanho inválido.");
        info.checksum = checksum_initial;
        std::array<std::byte, 8> magic{};
        consume(magic);
        if (magic != signature) throw PersistenceError("Assinatura XYWORLD inválida.");
        std::array<std::byte, 8> header{};
        consume(header);
        std::size_t at = 0;
        if (unpack<std::uint32_t>(header, at) != format_version) throw IncompatibleSave("Versão de salvamento incompatível.");
        if (unpack<std::uint32_t>(header, at) != 0x01020304) throw IncompatibleSave("Ordem de bytes incompatível.");
    }

    template<class T> static T unpack(std::span<const std::byte> data, std::size_t& pos) {
        std::uint64_t bits{};
        for (std::size_t i = 0; i < sizeof(T); ++i)
            bits |= std::uint64_t{std::to_integer<unsigned char>(data[pos++])} << (8 * i);
        return static_cast<T>(bits);
    }

    void consume(std::span<std::byte> data) {
        const auto start = Timer::now();
        if (!file.read(reinterpret_cast<char*>(data.data()), data.size())) throw PersistenceError("Arquivo truncado.");
        info.io_ms += milliseconds(start);
        info.checksum = hash(data, info.checksum);
        info.file_bytes += data.size();
    }

    Frame header() {
        std::array<std::byte, 25> data{};
        consume(data);
        std::size_t i = 0;
        return {unpack<std::uint16_t>(data, i), unpack<std::uint16_t>(data, i), unpack<std::uint32_t>(data, i),
            unpack<std::uint32_t>(data, i), unpack<std::uint32_t>(data, i), unpack<std::uint8_t>(data, i),
            unpack<std::uint64_t>(data, i)};
    }

    void marker(const Frame& f) {
        if (f.raw || f.packed || f.method || f.digest) throw PersistenceError("Marcador de bloco inválido.");
    }

    void payload(const Frame& f) {
        if (f.raw == 0 || f.raw > frame_limit || f.packed == 0 || f.packed > frame_limit ||
            f.method > 1 || info.raw_bytes + f.raw > archive_limit || info.file_bytes + f.packed > archive_limit)
            throw PersistenceError("Tamanho ou método de quadro inválido.");
        raw.resize(f.raw);
        if (f.method == 0) {
            if (f.packed != f.raw) throw PersistenceError("Quadro sem compressão com tamanho divergente.");
            consume(raw);
        } else {
            compressed.resize(f.packed);
            consume(compressed);
            const auto start = Timer::now();
            if (ZSTD_getFrameContentSize(compressed.data(), compressed.size()) != f.raw ||
                ZSTD_findFrameCompressedSize(compressed.data(), compressed.size()) != f.packed)
                throw PersistenceError("Tamanho declarado pelo Zstandard divergente.");
            const auto size = ZSTD_decompressDCtx(context.get(), raw.data(), raw.size(), compressed.data(), compressed.size());
            check_zstd(size);
            if (size != f.raw) throw PersistenceError("Tamanho descomprimido divergente.");
            info.codec_ms += milliseconds(start);
        }
        if (hash(raw) != f.digest) throw PersistenceError("Checksum do quadro divergente.");
        info.raw_bytes += raw.size();
        cursor = 0;
    }

    Frame next() {
        auto f = header();
        if (f.type != type || f.index != index++) throw PersistenceError("Sequência de blocos inválida.");
        if (f.version != version) throw IncompatibleSave("Versão de bloco incompatível.");
        return f;
    }

    ArchiveInfo close(Frame f) {
        if (f.type || f.version || f.index) throw PersistenceError("Blocos adicionais inesperados.");
        marker(f);
        if (file.peek() != std::char_traits<char>::eof()) throw PersistenceError("Dados após o fim do arquivo.");
        return info;
    }
};

ArchiveReader::ArchiveReader(const std::filesystem::path& path) : impl_(std::make_unique<Impl>(path)) {}
ArchiveReader::~ArchiveReader() = default;

void ArchiveReader::begin(std::uint16_t type, std::uint16_t version) {
    if (impl_->type || !type) throw PersistenceError("Ordem de leitura inválida.");
    impl_->type = type;
    impl_->version = version;
    impl_->index = 0;
    impl_->raw.clear();
    impl_->cursor = 0;
}

void ArchiveReader::bytes(std::span<std::byte> value) {
    if (!impl_->type) throw PersistenceError("Bloco ausente.");
    while (!value.empty()) {
        if (impl_->cursor == impl_->raw.size()) impl_->payload(impl_->next());
        const auto count = std::min(value.size(), impl_->raw.size() - impl_->cursor);
        std::copy_n(impl_->raw.begin() + impl_->cursor, count, value.begin());
        impl_->cursor += count;
        value = value.subspan(count);
    }
}

void ArchiveReader::end() {
    if (!impl_->type || impl_->cursor != impl_->raw.size()) throw PersistenceError("Bloco contém campos extras.");
    impl_->marker(impl_->next());
    impl_->type = 0;
}

ArchiveInfo ArchiveReader::finish() { return impl_->close(impl_->header()); }

ArchiveInfo ArchiveReader::verify() {
    std::uint16_t previous{};
    for (;;) {
        auto f = impl_->header();
        if (!f.type) return impl_->close(f);
        if (f.type <= previous || !f.version || f.index != 0) throw PersistenceError("Bloco inválido ou duplicado.");
        previous = f.type;
        impl_->type = f.type;
        impl_->version = f.version;
        impl_->index = 1;
        while (f.raw != 0) {
            impl_->payload(f);
            f = impl_->next();
        }
        impl_->marker(f);
    }
}

void durable_file(const std::filesystem::path& path) {
#ifdef _WIN32
    const HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                    FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) throw PersistenceError("Falha ao abrir o arquivo para FlushFileBuffers.");
    const bool okay = FlushFileBuffers(file) != FALSE;
    CloseHandle(file);
#else
    const int file = open(path.c_str(), O_RDWR);
    if (file < 0) throw PersistenceError("Falha ao abrir o arquivo para fsync.");
    const bool okay = fsync(file) == 0;
    close(file);
#endif
    if (!okay) throw PersistenceError("Falha ao sincronizar o arquivo.");
}

void publish_file(const std::filesystem::path& temporary, const std::filesystem::path& published) {
    if (temporary.parent_path() != published.parent_path()) throw PersistenceError("Publicação fora do diretório de origem.");
#ifdef _WIN32
    if (!MoveFileExW(temporary.c_str(), published.c_str(), MOVEFILE_WRITE_THROUGH))
        throw PersistenceError("Falha ao publicar a revisão.");
#else
    if (link(temporary.c_str(), published.c_str()) != 0 || unlink(temporary.c_str()) != 0)
        throw PersistenceError("Falha ao publicar a revisão.");
    const int directory = open(published.parent_path().c_str(), O_RDONLY | O_DIRECTORY);
    if (directory < 0) throw PersistenceError("Falha ao abrir o diretório da revisão.");
    const bool okay = fsync(directory) == 0;
    close(directory);
    if (!okay) throw PersistenceError("Falha ao sincronizar o diretório da revisão.");
#endif
}

}
