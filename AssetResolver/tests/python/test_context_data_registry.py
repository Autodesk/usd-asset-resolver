import unittest

from pxr import Ar
from AdskUsdAssetResolver import ContextDataBuilder, ContextDataRegistry

class TestContextDataBuilder(unittest.TestCase):
    def setUp(self):
        # Create a new registered context data set for each test
        self.ext = ContextDataRegistry.RegisterContextData("ContextDataSetTest")
        
    def tearDown(self):
        ContextDataRegistry.RemoveContextData("ContextDataSetTest")

    def test_add_static_token(self):
        result = self.ext.AddStaticToken("TOKEN", "VALUE")
        self.assertIsInstance(result, ContextDataBuilder)
        tokens = ContextDataRegistry.GetContextData("ContextDataSetTest").GetMappingPairs()
        self.assertEqual(tokens[0][1], 's"VALUE"')

    def test_add_dynamic_token(self):
        def token_evaluator():
            return "DYNAMIC_VALUE"
        result = self.ext.AddDynamicToken("DYN_TOKEN", token_evaluator)
        self.assertIsInstance(result, ContextDataBuilder)
        tokens = ContextDataRegistry.GetContextData("ContextDataSetTest").GetMappingPairs()
        self.assertEqual(tokens[0][1], 'd"DYNAMIC_VALUE"')

    def test_add_search_path(self):
        result = self.ext.AddSearchPath("/tmp/assets")
        self.assertIsInstance(result, ContextDataBuilder)
        paths = ContextDataRegistry.GetContextData("ContextDataSetTest").GetSearchPaths()
        self.assertEqual(paths[0], '/tmp/assets')

    def test_add_path_remapping(self):
        result = self.ext.AddPathRemapping("/old/path", "/new/path")
        self.assertIsInstance(result, ContextDataBuilder)
        paths = ContextDataRegistry.GetContextData("ContextDataSetTest").GetRemappingPaths()
        self.assertEqual(paths[0][0], '/old/path')
        self.assertEqual(paths[0][1], '/new/path')

    def test_add_remapping_regex(self):
        result = self.ext.AddRemappingRegex(r"foo.*bar", "/remapped/path")
        self.assertIsInstance(result, ContextDataBuilder)
        paths = ContextDataRegistry.GetContextData("ContextDataSetTest").GetRemappingRegex()
        self.assertEqual(paths[0][0], 'foo.*bar')
        self.assertEqual(paths[0][1], '/remapped/path')

class TestContextDataRegistry(unittest.TestCase):
    def test_register_context_data(self):
        ext = ContextDataRegistry.RegisterContextData("ContextDataRegistryTest")
        self.assertIsInstance(ext, ContextDataBuilder)

if __name__ == "__main__":
    unittest.main()