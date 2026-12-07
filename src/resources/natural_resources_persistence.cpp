#include "eldoria/resources/natural_resources_persistence.hpp"
#include "eldoria/simulation/persistence/save_game.hpp"
#include <algorithm>
#include <iomanip>
#include <map>
#include <sstream>
#include <stdexcept>
namespace eldoria::resources {
namespace persistence = ::eldoria::simulation::persistence;
namespace {
constexpr std::uint32_t manifest_magic=0x4d535245U,manifest_version=1U,part_schema=1U;
using persistence::SnapshotParticipant;
class ResourceParticipant final:public SnapshotParticipant{
public:
 ResourceParticipant(std::string id,std::uint32_t schema,std::vector<std::byte>payload):id_(std::move(id)),schema_(schema),payload_(std::move(payload)){}
 std::string_view participant_id()const noexcept override{return id_;}
 std::uint32_t schema_version()const noexcept override{return schema_;}
 std::vector<std::byte>capture_state()const override{return payload_;}
 const std::vector<std::byte>&payload()const noexcept{return payload_;}
private:std::string id_;std::uint32_t schema_;std::vector<std::byte>payload_;
};
struct Writer{std::vector<std::byte>v;void u8(std::uint8_t x){v.push_back(static_cast<std::byte>(x));}void u32(std::uint32_t x){for(unsigned i=0;i<4;++i)u8(static_cast<std::uint8_t>(x>>(8U*i)));}void u64(std::uint64_t x){for(unsigned i=0;i<8;++i)u8(static_cast<std::uint8_t>(x>>(8U*i)));}};
struct Reader{std::span<const std::byte>v;std::size_t p{};std::uint8_t u8(){if(p>=v.size())throw std::invalid_argument("Resource manifest truncated");return std::to_integer<std::uint8_t>(v[p++]);}std::uint32_t u32(){std::uint32_t x=0;for(unsigned i=0;i<4;++i)x|=static_cast<std::uint32_t>(u8())<<(8U*i);return x;}std::uint64_t u64(){std::uint64_t x=0;for(unsigned i=0;i<8;++i)x|=static_cast<std::uint64_t>(u8())<<(8U*i);return x;}};
std::string chunk_id(std::size_t i){std::ostringstream s;s<<"eldoria.resources.v1.chunk."<<std::setw(3)<<std::setfill('0')<<i;return s.str();}
struct Manifest{std::uint64_t total{},content_hash{},metadata_hash{},catalog_hash{};std::uint32_t chunk_bytes{},chunks{};};
std::vector<std::byte>encode_manifest(const Manifest&m){Writer w;w.u32(manifest_magic);w.u32(manifest_version);w.u64(m.total);w.u32(m.chunk_bytes);w.u32(m.chunks);w.u64(m.content_hash);w.u64(m.metadata_hash);w.u64(m.catalog_hash);return std::move(w.v);}
}
std::vector<std::unique_ptr<persistence::SnapshotParticipant>>create_natural_resource_snapshot_participants(const NaturalResourceWorld&w,std::size_t chunk_bytes){
 if(!chunk_bytes||chunk_bytes>persistence::maximum_payload_size)throw std::invalid_argument("Resource snapshot chunk size outside payload bound");
 auto bytes=w.canonical_bytes();if(!bytes)throw std::invalid_argument(bytes.error().message);const auto&v=bytes.value();const auto count=std::max<std::size_t>(1U,(v.size()+chunk_bytes-1U)/chunk_bytes);
 if(count>natural_resource_snapshot_max_chunks||v.size()>persistence::maximum_save_size)throw std::length_error("Resource snapshot exceeds participant chunk capacity");
 Manifest m{v.size(),w.canonical_hash,w.metadata_hash,w.catalog_hash,static_cast<std::uint32_t>(chunk_bytes),static_cast<std::uint32_t>(count)};
 std::vector<std::unique_ptr<SnapshotParticipant>>out;out.reserve(count+1U);out.push_back(std::make_unique<ResourceParticipant>(std::string{natural_resource_snapshot_manifest_id},part_schema,encode_manifest(m)));
 for(std::size_t i=0;i<count;++i){auto first=i*chunk_bytes,last=std::min(v.size(),first+chunk_bytes);std::vector<std::byte>chunk(v.begin()+static_cast<std::ptrdiff_t>(first),v.begin()+static_cast<std::ptrdiff_t>(last));out.push_back(std::make_unique<ResourceParticipant>(chunk_id(i),part_schema,std::move(chunk)));}return out;
}
void register_natural_resource_snapshot_factories(persistence::SnapshotParticipantRegistry&r){
 r.register_factory(std::string{natural_resource_snapshot_manifest_id},[](std::uint32_t schema,std::span<const std::byte>p){if(schema!=part_schema||p.size()>persistence::maximum_payload_size)throw std::invalid_argument("Resource manifest schema/size invalid");return std::unique_ptr<SnapshotParticipant>(std::make_unique<ResourceParticipant>(std::string{natural_resource_snapshot_manifest_id},schema,std::vector<std::byte>(p.begin(),p.end())));});
 for(std::size_t i=0;i<natural_resource_snapshot_max_chunks;++i){auto id=chunk_id(i);r.register_factory(id,[id](std::uint32_t schema,std::span<const std::byte>p){if(schema!=part_schema||p.size()>persistence::maximum_payload_size)throw std::invalid_argument("Resource chunk schema/size invalid");return std::unique_ptr<SnapshotParticipant>(std::make_unique<ResourceParticipant>(id,schema,std::vector<std::byte>(p.begin(),p.end())));});}
}
core::Result<NaturalResourceWorld>assemble_natural_resource_snapshot(const persistence::RestoredParticipants&restored){
 try{
  const ResourceParticipant*manifest=nullptr;std::map<std::size_t,const ResourceParticipant*>chunks;
  constexpr std::string_view prefix="eldoria.resources.v1.chunk.";
  for(const auto&p:restored.active){auto*q=dynamic_cast<const ResourceParticipant*>(p.get());if(!q)continue;if(q->participant_id()==natural_resource_snapshot_manifest_id){if(manifest)return core::Result<NaturalResourceWorld>::failure({core::ErrorCode::invalid_state,"Duplicate resource manifest"});manifest=q;}else if(q->participant_id().starts_with(prefix)){auto suffix=q->participant_id().substr(prefix.size());if(suffix.size()!=3||!std::all_of(suffix.begin(),suffix.end(),[](char c){return c>='0'&&c<='9';}))return core::Result<NaturalResourceWorld>::failure({core::ErrorCode::invalid_argument,"Malformed resource chunk id"});auto n=static_cast<std::size_t>((suffix[0]-'0')*100+(suffix[1]-'0')*10+(suffix[2]-'0'));if(!chunks.emplace(n,q).second)return core::Result<NaturalResourceWorld>::failure({core::ErrorCode::invalid_state,"Duplicate resource chunk"});}}
  if(!manifest)return core::Result<NaturalResourceWorld>::failure({core::ErrorCode::not_found,"Resource manifest missing"});
  Reader r{manifest->payload()};if(r.u32()!=manifest_magic||r.u32()!=manifest_version)return core::Result<NaturalResourceWorld>::failure({core::ErrorCode::unsupported,"Resource manifest magic/version unsupported"});
  Manifest m{};m.total=r.u64();m.chunk_bytes=r.u32();m.chunks=r.u32();m.content_hash=r.u64();m.metadata_hash=r.u64();m.catalog_hash=r.u64();if(r.p!=r.v.size())return core::Result<NaturalResourceWorld>::failure({core::ErrorCode::invalid_argument,"Resource manifest trailing bytes"});
  if(!m.total||m.total>persistence::maximum_save_size||!m.chunk_bytes||m.chunk_bytes>persistence::maximum_payload_size||!m.chunks||m.chunks>natural_resource_snapshot_max_chunks||m.chunks!=(m.total+m.chunk_bytes-1U)/m.chunk_bytes||chunks.size()!=m.chunks)return core::Result<NaturalResourceWorld>::failure({core::ErrorCode::invalid_state,"Resource chunk manifest bounds invalid"});
  std::vector<std::byte>data;data.reserve(static_cast<std::size_t>(m.total));for(std::size_t i=0;i<m.chunks;++i){auto it=chunks.find(i);if(it==chunks.end())return core::Result<NaturalResourceWorld>::failure({core::ErrorCode::not_found,"Resource snapshot chunk missing"});auto expected=std::min<std::uint64_t>(m.chunk_bytes,m.total-static_cast<std::uint64_t>(i)*m.chunk_bytes);if(it->second->schema_version()!=part_schema||it->second->payload().size()!=expected)return core::Result<NaturalResourceWorld>::failure({core::ErrorCode::invalid_state,"Resource chunk size/schema mismatch"});const auto&chunk=it->second->payload();data.insert(data.end(),chunk.begin(),chunk.end());}
  auto world=NaturalResourceWorld::from_canonical_bytes(data);if(!world)return world;if(world.value().canonical_hash!=m.content_hash||world.value().metadata_hash!=m.metadata_hash||world.value().catalog_hash!=m.catalog_hash)return core::Result<NaturalResourceWorld>::failure({core::ErrorCode::invalid_state,"Resource manifest fingerprints mismatch"});return world;
 }catch(const std::exception&e){return core::Result<NaturalResourceWorld>::failure({core::ErrorCode::invalid_argument,e.what()});}
}
}
