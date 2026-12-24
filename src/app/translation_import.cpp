// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/translation_import.h"
#include "app/translation_manifest.h"
#include "rom/sha256.h"
#include <fstream>
#include <cstdio>
#include <cerrno>

namespace psmodern::app {
namespace {
using manifest::Entry;
// Milestone 21 pack: the fourteen members of the two English scripts,
// concatenated in manifest order. It is still read, never written.
constexpr auto english_filename="sms-power-v2.6.1.pack";
constexpr Entry english_entries[]={
#include "translation_manifest.inc"
};
// Milestone 23 pack: a format line, then all fifty members in manifest order.
constexpr auto scripts_filename="sms-power-v2.6.1-scripts.pack";
constexpr std::string_view scripts_header="psmodern-sms-power-pack 2 v2.6.1 eight-scripts\n";
constexpr auto brazil_filename="sms-power-v2.7-pt-br.pack";
constexpr std::string_view brazil_header="psmodern-sms-power-pack 3 v2.7 pt-br\n";
template<std::size_t N>
constexpr std::size_t total_size(const Entry (&entries)[N]) {std::size_t n=0;for (const auto& e:entries) n+=e.size;return n;}
std::filesystem::path folder(const std::filesystem::path& root) {
    auto path=root/"translations";
    std::filesystem::create_directories(path);
    return path;
}
template<std::size_t N>
std::shared_ptr<TranslationPack> read_pack(const std::filesystem::path& file,std::string_view header,const Entry (&entries)[N]) {
    const auto size=header.size()+total_size(entries);
    auto cache=read_text_file(file,size,"translation pack");
    if (cache.size()!=size || !std::string_view(cache).starts_with(header)) throw std::runtime_error("Incomplete translation pack.");
    TranslationMembers members;
    std::string_view next(cache);
    next.remove_prefix(header.size());
    for (const auto& e:entries) {
        const auto part=next.substr(0,e.size);
        if (sha256({reinterpret_cast<const unsigned char*>(part.data()),part.size()})!=e.digest)
            throw std::runtime_error("Installed translation pack failed verification.");
        members.emplace(e.name,part);
        next.remove_prefix(e.size);
    }
    return std::make_shared<TranslationPack>(parse_translation(members));
}
}
bool InstalledTranslation::available(ScriptId script) const { return pack && pack->available(script); }
std::string_view translation_pack_filename() { return scripts_filename; }
InstalledTranslation load_translation(const std::filesystem::path& root) {
    const auto dir=root/"translations";
    std::optional<std::string> warning;
    const auto load=[&](const char* name,std::string_view header,const auto& entries) -> std::shared_ptr<TranslationPack> {
        try {
            if (std::filesystem::exists(dir/name)) return read_pack(dir/name,header,entries);
        } catch(const std::exception& e) {
            warning=warning ? *warning+" "+e.what() : std::string(e.what());
        }
        return {};
    };
    auto pack=load(scripts_filename,scripts_header,manifest::scripts);
    if (!pack) pack=load(english_filename,{},english_entries);
    // The separate update wins in either install order. A damaged update
    // leaves every verified older script available, including PT-BR.
    if (auto brazil=load(brazil_filename,brazil_header,manifest::brazil)) {
        if (!pack) pack=std::move(brazil);
        else {
            constexpr auto index=std::size_t(ScriptId::pt_br);
            pack->variants[index]=std::move(brazil->variants[index]);
            pack->brazil_update=true;
        }
    }
    return {std::move(pack),warning};
}
TranslationImport::TranslationImport(const std::filesystem::path& root)
    :root_(folder(root)),lock_(root_/"import.lock") {
    // Reclaim only our own staging names, under the same lock as the picker.
    for (const auto& file:std::filesystem::directory_iterator(root_)) {
        const auto name=file.path().filename().u8string();
        const bool provider_file=name.starts_with(u8"picked-") && name.ends_with(u8".zip") &&
            name.size()>11 && name.find_first_not_of(u8"0123456789-",7)==name.size()-4;
        if ((name==u8"import.stage" || provider_file) && !std::filesystem::is_directory(file.symlink_status()))
            std::filesystem::remove(file.path());
    }
}
InstalledTranslation TranslationImport::publish(const std::filesystem::path& source) {
    const auto stage=root_/"import.stage";
    if (!std::filesystem::is_regular_file(source)) throw std::runtime_error("Choose a translation ZIP file.");
    std::ifstream in(source,std::ios::binary);
#ifdef _WIN32
    auto* handle=_wfopen(stage.c_str(),L"wbx");
#else
    auto* handle=std::fopen(stage.c_str(),"wbx");
#endif
    if (!handle) throw std::system_error(errno,std::generic_category(),"Creating translation staging file");
    struct Cleanup {
        std::filesystem::path file;
        ~Cleanup(){std::error_code ignored;std::filesystem::remove(file,ignored);}
    } cleanup{stage};
    std::unique_ptr<std::FILE,decltype(&std::fclose)> out(handle,&std::fclose);
    std::array<char,32768> chunk;
    std::size_t total=0;
    do {
        in.read(chunk.data(),chunk.size());
        const auto read=in.gcount();
        total+=read;
        if (total>translation_zip_limit) throw std::runtime_error("Translation ZIP exceeds 64 MiB.");
        if (std::fwrite(chunk.data(),1,read,out.get())!=static_cast<std::size_t>(read)) throw std::runtime_error("Cannot stage translation ZIP.");
    } while (in);
    const auto closed=std::fclose(out.release());
    if (!in.eof() || in.bad() || closed) throw std::runtime_error("Cannot copy translation ZIP.");
    return install(read_translation_archive(stage));
}
InstalledTranslation TranslationImport::publish(std::span<const unsigned char> archive) {
    return install(read_translation_archive(archive));
}
InstalledTranslation TranslationImport::install(const TranslationMembers& members) {
    // Parse before publishing, then refresh the same combination Play reads.
    const auto pack=parse_translation(members);
    if (!pack.brazil_update)
        for (const auto script:all_scripts)
            if (!pack.available(script)) throw std::runtime_error("Translation archive lacks a script.");
    const auto publish_pack=[&](const char* name,std::string_view header,const auto& entries) {
        std::string cache(header);
        cache.reserve(header.size()+total_size(entries));
        for (const auto& e:entries) cache+=members.at(std::string(e.name));
        atomic_text(root_/name,cache);
    };
    try {
        if (pack.brazil_update) publish_pack(brazil_filename,brazil_header,manifest::brazil);
        else publish_pack(scripts_filename,scripts_header,manifest::scripts);
    } catch(const PublishedWithoutSync& e) {
        auto installed=load_translation(root_.parent_path());
        installed.warning=e.what();
        return installed;
    }
    return load_translation(root_.parent_path());
}
}
