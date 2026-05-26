#include <gtest/gtest.h>

#include "query/vector_block_builder.hpp"

using namespace memoriadb;

/**
 * @brief Verifies VectorBlockBuilder creates contiguous vector layout.
 */
TEST(VectorBlockBuilderTest, BuildCreatesContiguousVectorLayout)
{
    std::vector<core::EmbeddingRecord> embeddings;

    core::EmbeddingRecord first;
    first.embedding_id = 1;
    first.content_id = 10;
    first.dimension = 3;
    first.vector = {1.0F, 2.0F, 3.0F};

    core::EmbeddingRecord second;
    second.embedding_id = 2;
    second.content_id = 20;
    second.dimension = 3;
    second.vector = {4.0F, 5.0F, 6.0F};

    embeddings.push_back(first);
    embeddings.push_back(second);

    const query::VectorBlock block =
        query::VectorBlockBuilder::Build(embeddings);

    ASSERT_EQ(block.dimension, 3);
    ASSERT_EQ(block.vector_count, 2);

    ASSERT_EQ(block.embedding_ids.size(), 2);
    ASSERT_EQ(block.content_ids.size(), 2);

    EXPECT_EQ(block.embedding_ids[0], 1);
    EXPECT_EQ(block.embedding_ids[1], 2);

    EXPECT_EQ(block.content_ids[0], 10);
    EXPECT_EQ(block.content_ids[1], 20);

    ASSERT_EQ(block.vector_data.size(), 6);

    EXPECT_FLOAT_EQ(block.vector_data[0], 1.0F);
    EXPECT_FLOAT_EQ(block.vector_data[1], 2.0F);
    EXPECT_FLOAT_EQ(block.vector_data[2], 3.0F);

    EXPECT_FLOAT_EQ(block.vector_data[3], 4.0F);
    EXPECT_FLOAT_EQ(block.vector_data[4], 5.0F);
    EXPECT_FLOAT_EQ(block.vector_data[5], 6.0F);
}