#include <benchmark/benchmark.h>

#include <filesystem>

#include "api/id_generator.hpp"
#include "api/memory_writer.hpp"
#include "query/query_engine_impl.hpp"
#include "query/query_request.hpp"
#include "storage/common/storage_factory.hpp"
#include "storage/common/storage_mode.hpp"
#include "storage/disk/file_store_config.hpp"

namespace
{

std::filesystem::path GetBenchmarkPath(std::size_t num_records, std::size_t dimension)
{
    return "benchmark_data/file_query_" +
           std::to_string(num_records) + "_" +
           std::to_string(dimension);
}

void RemoveDirectory(const std::filesystem::path& path)
{
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
}

std::vector<float> MakeVector(std::size_t dimension, std::size_t seed)
{
    std::vector<float> v(dimension, 0.0F);

    for (std::size_t i = 0; i < dimension; i++)
    {
        v[i] = static_cast<float>(((i + seed) % 11) + 1) * 0.05F;
    }

    return v;
}

memoriadb::query::QueryRequest MakeRequest(std::size_t dimension)
{
    memoriadb::query::QueryRequest request;

    request.embedding_space_id = "test_space";
    request.dimension = static_cast<std::uint32_t>(dimension);
    request.distance_metric = memoriadb::core::DistanceMetric::Cosine;
    request.top_k = 10;

    request.tenant_id = "tenant_1";
    request.app_id = "app_1";
    request.agent_id = "agent_1";
    request.user_id = "user_1";
    request.session_id = "session_1";

    request.query_vector = MakeVector(dimension, 0);

    return request;
}

void Populate(memoriadb::api::MemoryWriter& writer,
              std::size_t num_records,
              std::size_t dimension)
{
    for (std::size_t i = 0; i < num_records; i++)
    {
        memoriadb::core::ContentRecord content;
        content.content_id = 0;
        content.tenant_id = "tenant_1";
        content.app_id = "app_1";
        content.agent_id = "agent_1";
        content.user_id = "user_1";
        content.session_id = "session_1";
        content.external_object_id = "content_" + std::to_string(i);
        content.modality = memoriadb::core::Modality::Text;
        content.raw_text = "content " + std::to_string(i);
        content.created_at = 1000 + i;
        content.updated_at = content.created_at;
        content.version_number = 1;

        writer.AppendContentRecord(content);

        memoriadb::core::EmbeddingRecord emb;
        emb.embedding_id = 0;
        emb.content_id = content.content_id;
        emb.embedding_space_id = "test_space";
        emb.embedding_model = "model";
        emb.dimension = static_cast<std::uint32_t>(dimension);
        emb.distance_metric = memoriadb::core::DistanceMetric::Cosine;
        emb.vector = MakeVector(dimension, i);
        emb.created_at = content.created_at;

        writer.AppendEmbeddingRecord(emb);
    }
}

} // namespace

static void FileBackedQueryBenchmark(benchmark::State& state)
{
    const std::size_t num_records = state.range(0);
    const std::size_t dimension = state.range(1);

    const auto path = GetBenchmarkPath(num_records, dimension);
    RemoveDirectory(path);

    memoriadb::storage::FileStoreConfig config;
    config.root_data_directory = path;

    {
        auto content_store = memoriadb::storage::StorageFactory::CreateContentStore(memoriadb::storage::StorageMode::FileBacked,
                                                                                    "tenant_1",
                                                                                    config);

        auto embedding_store = memoriadb::storage::StorageFactory::CreateEmbeddingStore(memoriadb::storage::StorageMode::FileBacked,
                                                                                        "tenant_1",
                                                                                        config);

        auto relationship_store = memoriadb::storage::StorageFactory::CreateRelationshipStore(memoriadb::storage::StorageMode::FileBacked,
                                                                                              "tenant_1",
                                                                                              config);

        memoriadb::api::AtomicIdGenerator id_gen;

        memoriadb::api::MemoryWriter writer(*content_store,
                                             *embedding_store,
                                             *relationship_store,
                                             id_gen);

        Populate(writer, num_records, dimension);
    }

    auto content_store = memoriadb::storage::StorageFactory::CreateContentStore(memoriadb::storage::StorageMode::FileBacked,
                                                                                "tenant_1",
                                                                                config);

    auto embedding_store = memoriadb::storage::StorageFactory::CreateEmbeddingStore(memoriadb::storage::StorageMode::FileBacked,
                                                                                    "tenant_1",
                                                                                    config);

    memoriadb::query::QueryEngineImpl engine(*content_store, *embedding_store);
    auto request = MakeRequest(dimension);

    for (auto _ : state)
    {
        auto result = engine.Search(request);
        benchmark::DoNotOptimize(result);
    }

    state.SetItemsProcessed(state.iterations() * num_records);

    RemoveDirectory(path);
}

BENCHMARK(FileBackedQueryBenchmark)
    ->Args({1000, 128})
    ->Args({10000, 128})
    ->Args({10000, 512});

BENCHMARK_MAIN();